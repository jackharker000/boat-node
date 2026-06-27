#include "config.h"

#include "tdma.h"

namespace srt {

NodeConfig &mutableConfig() {
  static NodeConfig cfg{};
  return cfg;
}

const NodeConfig &config() { return mutableConfig(); }

bool isConfigSane(const NodeConfig &cfg) {
  const TdmaSchedule schedule{cfg.slot_index, cfg.slot_count, cfg.toa_ms, cfg.guard_ms};
  if (!isScheduleValid(schedule)) {
    return false;
  }

  const uint32_t frame_ms = frameDurationMs(schedule);

  // A stale-fix threshold longer than a whole frame would let a node transmit a
  // fix that is already a frame old; one shorter than the GPS update interval
  // would reject every otherwise-valid fix. Keep it in (GPS interval, frame).
  const uint32_t gps_update_interval_ms = 500;  // 2 Hz u-blox replay cadence
  if (cfg.fix_thresholds.max_fix_age_ms < gps_update_interval_ms) {
    return false;
  }
  if (cfg.fix_thresholds.max_fix_age_ms >= frame_ms) {
    return false;
  }
  return true;
}

}  // namespace srt
