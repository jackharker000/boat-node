#include "config.h"
#include "gps.h"
#include "power.h"
#include "radio.h"
#include "selftest.h"
#include "tdma.h"
#include "timesync.h"
#include "watchdog.h"

#ifdef ARDUINO
#include <Arduino.h>
#endif

namespace {

enum class NodeState {
  Boot,
  SelfTest,
  AcquireGps,
  SyncToFrame,
  Run,
};

srt::GpsDriver gps;
srt::RadioDriver radio;
srt::PowerManager power;
srt::SelfTest selftest;
srt::TimeSync time_sync;
srt::Watchdog watchdog;
NodeState state = NodeState::Boot;
uint16_t sequence = 0;

uint64_t monotonicMs() {
#ifdef ARDUINO
  return millis();
#else
  return 0;
#endif
}

bool shouldTransmit(const srt::GpsFix &fix, uint64_t now_ms, uint64_t frame_epoch_ms) {
  const srt::NodeConfig &cfg = srt::config();
  const srt::TdmaSchedule schedule{
      cfg.slot_index,
      cfg.slot_count,
      cfg.slot_duration_ms,
      cfg.guard_ms,
  };

  if (!srt::isScheduleValid(schedule)) {
    return false;
  }

  const srt::SlotWindow window = srt::slotWindowFor(frame_epoch_ms, now_ms, schedule);
  return srt::isFixUsable(fix, cfg.fix_thresholds) && srt::isWithinTxWindow(now_ms, window);
}

void enterRunLoop() {
  srt::GpsFix fix{};
  gps.poll();

  const uint64_t now_ms = monotonicMs();
  const srt::NodeConfig &cfg = srt::config();
  const bool synced = time_sync.isSynced(now_ms, cfg.sync_loss_timeout_ms);

  if (!synced) {
    state = NodeState::AcquireGps;
    return;
  }

  if (!gps.latestUsableFix(fix)) {
    return;
  }

  const uint64_t frame_epoch_ms = 0;
  if (!shouldTransmit(fix, now_ms, frame_epoch_ms)) {
    return;
  }

  srt::UplinkPacket packet{};
  packet.node_id = cfg.node_id;
  packet.sequence = sequence++;
  packet.latitude_e7 = fix.latitude_e7;
  packet.longitude_e7 = fix.longitude_e7;
  packet.speed_cms = fix.speed_cms;
  packet.course_cdeg = fix.course_cdeg;
  packet.battery_mv = power.batteryMillivolts();
  packet.gps_time = fix.unix_time;
  packet.flags = srt::PACKET_FLAG_FIX_VALID;
  if (power.isLowBattery()) {
    packet.flags |= srt::PACKET_FLAG_LOW_BATTERY;
  }

  radio.transmit(packet);
}

}  // namespace

#ifdef ARDUINO
void setup() {
  Serial.begin(115200);
  state = NodeState::Boot;
}

void loop() {
  watchdog.feed();

  switch (state) {
    case NodeState::Boot:
      watchdog.begin();
      power.begin();
      gps.begin();
      radio.begin();
      state = NodeState::SelfTest;
      break;
    case NodeState::SelfTest:
      selftest.run();
      state = NodeState::AcquireGps;
      break;
    case NodeState::AcquireGps:
      gps.poll();
      state = NodeState::SyncToFrame;
      break;
    case NodeState::SyncToFrame:
      state = NodeState::Run;
      break;
    case NodeState::Run:
      enterRunLoop();
      break;
  }
}
#endif

