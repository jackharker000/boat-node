// Boat-node firmware entrypoint.
//
// The entire run loop is hardware glue and is therefore Arduino-only. All of
// the timing-critical decision logic lives in the pure, unit-tested modules
// (controller, tdma, packet, beacon); this file just gathers inputs from the
// drivers, hands them to NodeController::tick(), and applies the result. The
// native test build skips this translation unit entirely.
#ifdef ARDUINO

#include <Arduino.h>
#include <esp_system.h>

#include "beacon.h"
#include "clock.h"
#include "config.h"
#include "config_store.h"
#include "controller.h"
#include "diagnostics.h"
#include "gps.h"
#include "led.h"
#include "ota.h"
#include "power.h"
#include "provisioning.h"
#include "radio.h"
#include "selftest.h"
#include "timesync.h"
#include "watchdog.h"

namespace {

srt::GpsDriver gps;
srt::RadioDriver radio;
srt::PowerManager power;
srt::SelfTest selftest;
srt::TimeSync time_sync;
srt::Watchdog watchdog;
srt::MonotonicClock clock_src;
srt::NodeController controller(srt::config());
srt::OtaService ota;

// Default dock OTA passphrase. Change per-fleet in production; pairs with Secure
// Boot V2 + signed images at the bootloader for real image authenticity.
constexpr char kOtaApPassword[] = "srt-dock-ota";

// PPS interrupt hand-off: the ISR only stamps millis() and sets a flag; the
// TimeSync update happens in the loop (ISR-safe path).
volatile uint32_t g_pps_ms = 0;
volatile bool g_pps_pending = false;

// Beacon RX cadence.
constexpr uint32_t kBeaconPollMs = 2000;
constexpr uint32_t kBeaconWindowMs = 100;
bool g_beacon_seen = false;
srt::Beacon g_beacon{};
uint64_t g_last_beacon_poll_ms = 0;
uint64_t g_last_beacon_rx_ms = 0;  // monotonic time of the last VALID beacon

// Diagnostics / status snapshot.
uint8_t g_selftest_flags = 0;
srt::ControllerInput g_last_in{};
uint64_t g_last_diag_ms = 0;
constexpr uint32_t kDiagIntervalMs = 10000;

void IRAM_ATTR ppsIsr() {
  g_pps_ms = millis();
  g_pps_pending = true;
}

// Build and print an operator-readable status line from the latest inputs.
void printDiagnostics(uint64_t now) {
  srt::DiagInfo d{};
  d.state = controller.state();
  d.fix_usable = g_last_in.fix_usable;
  d.fix = g_last_in.fix;
  d.rssi_dbm = radio.lastRssiDbm();
  d.snr_db = radio.lastSnrDb();
  d.battery_mv = power.batteryMillivolts();
  d.low_battery = power.isLowBattery();
  d.slot_assigned = g_last_in.slot_assigned;
  d.slot_index = g_last_in.slot_index;
  d.last_beacon_age_ms =
      g_beacon_seen ? static_cast<uint32_t>(now - g_last_beacon_rx_ms) : UINT32_MAX;
  d.uptime_s = static_cast<uint32_t>(now / 1000);
  d.fault_flags = g_selftest_flags;
  d.fw_version = SRT_FIRMWARE_VERSION;

  char buf[256];
  srt::formatDiagnostics(d, buf, sizeof(buf));
  Serial.println(buf);
}

// Dock provisioning over serial: accumulate a line, apply it to the live config,
// and persist to NVS on `save`. Lets the same binary be configured per-boat at
// the dock without a custom build. Non-blocking; safe to call every loop.
void pollSerialProvisioning() {
  static char line[96];
  static size_t len = 0;
  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    if (c == '\n' || c == '\r') {
      if (len == 0) {
        continue;
      }
      line[len] = '\0';
      // `ota` enters dock OTA mode (brings up the soft-AP + OTA listener).
      if (strcmp(line, "ota") == 0) {
        char ssid[24];
        snprintf(ssid, sizeof(ssid), "srt-node-%u",
                 static_cast<unsigned>(srt::config().node_id));
        Serial.println(ota.begin(ssid, kOtaApPassword) ? "OTA mode on" : "OTA start failed");
        len = 0;
        continue;
      }
      // `diag` prints the current operator-readable status line.
      if (strcmp(line, "diag") == 0) {
        printDiagnostics(clock_src.nowMs());
        len = 0;
        continue;
      }
      char reply[128];
      const srt::ProvisionResult r =
          srt::applyProvisioningLine(line, srt::mutableConfig(), reply, sizeof(reply));
      if (r == srt::ProvisionResult::Save) {
        srt::config_store::save(srt::config());
        Serial.println("saved to NVS");
      } else {
        Serial.println(reply);
      }
      len = 0;
    } else if (len < sizeof(line) - 1) {
      line[len++] = c;
    }
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);

  // The ESP32 brown-out detector is left enabled at the bootloader default
  // (CONFIG_ESP32_BROWNOUT_DET_LVL) — we never disable it — so a sagging supply
  // forces a clean reset rather than a corrupt half-powered transmit. The
  // low/critical-battery policy (PowerManager) reduces rate then safe-shuts-down
  // before the rail droops that far. Surface a brown-out reset for diagnosis.
  if (esp_reset_reason() == ESP_RST_BROWNOUT) {
    Serial.println("WARN: recovered from brown-out reset");
  }

  // Load this unit's identity/calibration from NVS so the same binary runs on
  // every boat; compiled defaults stand in on first boot / blank NVS.
  srt::config_store::load(srt::mutableConfig());

  watchdog.begin();
  power.begin();
  gps.begin();
  const bool radio_ok = radio.begin();

  pinMode(srt::config().pins.gps_pps, INPUT);
  attachInterrupt(digitalPinToInterrupt(srt::config().pins.gps_pps), ppsIsr, RISING);
  pinMode(srt::config().pins.status_led, OUTPUT);

  // Power-on self-test result is captured (not discarded) and folded with live
  // driver health, then surfaced on every uplink via PACKET_FLAG_SELFTEST_FAULT.
  uint8_t st = selftest.run();
  if (!radio_ok) {
    st |= srt::SELFTEST_RADIO_FAULT;
  }
  g_selftest_flags = st;
  controller.setSelfTestFlags(st);

  // Commit this image (cancel rollback) if it booted healthy; otherwise the
  // bootloader rolls back to the previous good image on the next reset.
  ota.confirmBootOrRollback((st == srt::SELFTEST_OK) && radio_ok);

  controller.beginAcquire();
}

void loop() {
  watchdog.feed();
  pollSerialProvisioning();
  ota.loop();  // services OTA only while dock mode is active
  gps.poll();
  power.update();

  // PPS edge -> discipline the clock (consume the flag atomically).
  if (g_pps_pending) {
    noInterrupts();
    const uint32_t pps = g_pps_ms;
    g_pps_pending = false;
    interrupts();
    time_sync.onPpsEdge(pps);
  }

  // Feed the GPS whole-second UTC so the disciplined clock has an absolute ref.
  const uint32_t utc_sec = gps.latestUnixTime();
  if (utc_sec != 0) {
    time_sync.onUtcSecond(utc_sec);
  }

  const uint64_t now = clock_src.nowMs();
  const srt::NodeConfig &cfg = srt::config();

  // Periodically open a short RX window for the base beacon; a valid beacon
  // re-anchors the frame epoch / slot map / armed flag.
  if (now - g_last_beacon_poll_ms >= kBeaconPollMs) {
    g_last_beacon_poll_ms = now;
    srt::Beacon b{};
    if (radio.receiveBeaconWindow(kBeaconWindowMs, b)) {
      g_beacon = b;
      g_beacon_seen = true;
      g_last_beacon_rx_ms = now;
    }
  }

  srt::ControllerInput in{};
  in.now_ms = now;
  in.pps_synced = time_sync.isSynced(now, cfg.sync_loss_timeout_ms);
  in.utc_ms = in.pps_synced ? time_sync.gpsEpochMs(now) : 0;

  srt::GpsFix fix{};
  in.fix_usable = gps.latestUsableFix(fix);
  in.fix = fix;

  // Frame epoch + slot come from the beacon, which is the runtime authority.
  // The node adopts ONLY the slot the beacon assigns it; absent from the map ->
  // no slot -> silent. The epoch is trusted only while beacons keep arriving
  // (within the miss budget); a stale epoch -> epoch_valid false -> the
  // controller drops to SyncToFrame (TX off) rather than free-run on a possibly
  // outdated alignment. There is deliberately NO epoch-0 fallback: a node never
  // transmits on a self-invented frame alignment.
  const bool epoch_fresh =
      g_beacon_seen && srt::beaconEpochFresh(g_last_beacon_rx_ms, now, kBeaconPollMs,
                                             cfg.beacon_miss_budget);
  if (g_beacon_seen) {
    in.frame_epoch_ms = g_beacon.frame_epoch_ms;
    in.slot_count = g_beacon.slot_count;
    in.epoch_valid = in.pps_synced && g_beacon.armed && epoch_fresh;
    uint8_t my_slot = 0;
    if (epoch_fresh && g_beacon.armed && g_beacon.slotForNode(cfg.node_id, my_slot)) {
      in.slot_assigned = true;
      in.slot_index = my_slot;
    }
  } else {
    in.epoch_valid = false;
    in.slot_assigned = false;
  }

  in.battery_mv = power.batteryMillivolts();
  in.low_battery = power.isLowBattery();
  in.critical_battery = power.isCriticalBattery();

  g_last_in = in;
  const srt::ControllerOutput out = controller.tick(in);

  // Status LED reflects the current state (a self-test fault overrides it); a
  // periodic diagnostics line goes out on serial for bench/dock readout.
  {
    const srt::LedPattern pat =
        srt::ledPatternFor(out.state, g_selftest_flags != srt::SELFTEST_OK);
    const uint16_t period = pat.period();
    digitalWrite(cfg.pins.status_led,
                 srt::ledOn(pat, period ? static_cast<uint32_t>(now % period) : 0) ? HIGH : LOW);
  }
  if (now - g_last_diag_ms >= kDiagIntervalMs) {
    g_last_diag_ms = now;
    printDiagnostics(now);
  }

  if (out.safe_shutdown) {
    power.safeShutdown();  // does not return on hardware
    return;
  }
  if (out.transmit) {
    radio.transmit(out.packet);
  }
  if (out.sleep) {
    power.sleepUntil(out.sleep_until_ms, clock_src.nowMs());
  }
}

#endif  // ARDUINO
