#pragma once

#include <stdint.h>

namespace srt {

enum class Region : uint8_t {
  AS923_NZ = 0,
};

struct RadioConfig {
  Region region = Region::AS923_NZ;
  float frequency_mhz = 923.2f;
  uint8_t spreading_factor = 7;
  float bandwidth_khz = 125.0f;
  uint8_t coding_rate = 5;
  // 0x12 is the LoRaWAN "private network" sync word. This is a deliberate
  // non-LoRaWAN point-to-point link; the base receiver MUST use the identical
  // value or it silently hears nothing. Documented in PACKET_FORMAT.md.
  uint8_t sync_word = 0x12;
  uint16_t preamble_length = 8;
  bool tcxo_enabled = true;
};

struct PinConfig {
  // --- TTGO LoRa32 (LILYGO) SX1276 pinout. Boats C & D are this board. ---
  // GPS: no GPS module is fitted on these boards, so these UART pins are
  // unused in practice. gps_tx was 33, but DIO1 is now GPIO33 (see below), so
  // gps_tx is moved to an unused safe pin (GPIO13) to avoid the conflict.
  int gps_rx = 32;  // safe UART RX (unused on TTGO; no GPS fitted)
  int gps_tx = 13;  // moved off 33 to avoid clash with radio_dio1=33 (GPS unused)
  int gps_pps = 34;
  // SX1276 radio pins on the TTGO LoRa32 V2.x board:
  int radio_nss = 18;    // NSS / CS
  int radio_sck = 5;     // SPI SCK
  int radio_mosi = 27;   // SPI MOSI
  int radio_miso = 19;   // SPI MISO
  int radio_reset = 23;  // RST (V2.x; some boards use GPIO14 -- use 23, most common)
  int radio_dio0 = 26;   // DIO0: TX-done / RX-done IRQ for SX127x (was SX1262 DIO1)
  int radio_dio1 = 33;   // DIO1 (secondary GPIO)
  // NOTE: SX1276 has NO BUSY pin and NO TCXO (uses a crystal); radio_busy removed.
  int battery_adc = 35;
  int status_led = 2;
};

struct FixQualityThresholds {
  uint8_t min_satellites = 4;
  float max_hdop = 2.5f;
  // A fix older than this is treated as stale. Must comfortably exceed the GPS
  // update interval (~500 ms at 2 Hz) yet stay below one TDMA frame so a fix
  // taken early in the frame is still fresh when this node's slot arrives.
  // See isConfigSane() for the runtime check against the derived frame length.
  uint32_t max_fix_age_ms = 1500;
};

// Slot timing inputs. The slot duration is DERIVED (toa_ms + 2*guard_ms) by
// the TDMA module; it is never stored here, so the numbers cannot drift out of
// sync. With toa_ms=57 and guard_ms=20 the slot is 97 ms and a 50-slot frame
// is 4.85 s. See include/tdma.h and PACKET_FORMAT.md for the model.
struct NodeConfig {
  uint16_t node_id = 1;
  uint8_t slot_index = 0;
  uint8_t slot_count = 50;
  uint32_t toa_ms = 57;    // nominal LoRa time-on-air (SF7/BW125/CR4-5)
  uint32_t guard_ms = 20;  // per-end guard band
  uint32_t sync_loss_timeout_ms = 3000;
  // Beacons missed in a row before the frame epoch is distrusted (item 3). At
  // the default ~2 s beacon cadence this is ~6 s of grace.
  uint8_t beacon_miss_budget = 3;
  // Battery divider scale in milli-units: battery_mv = adc_pin_mv * scale/1000.
  // 2000 == a 2:1 divider. Field-calibrated via `set vbat_cal` (see power.h).
  uint16_t battery_scale_milli = 2000;
  RadioConfig radio;
  PinConfig pins;
  FixQualityThresholds fix_thresholds;
};

// The current effective configuration. Backed by a single mutable instance that
// the glue populates from NVS at boot (config_store::load); off-hardware it
// keeps the compiled defaults, so the pure logic and tests see stable values.
const NodeConfig &config();

// Mutable accessor for the NVS store and the dock provisioning path only.
// Application logic should read through config() and never mutate this.
NodeConfig &mutableConfig();

// Sanity-checks cross-cutting invariants that span otherwise-independent
// fields (e.g. max_fix_age_ms vs the derived frame duration). Returns false if
// the configuration is internally inconsistent. Pure; safe to unit-test.
bool isConfigSane(const NodeConfig &cfg);

}  // namespace srt
