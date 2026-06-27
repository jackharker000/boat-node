#include "timesync.h"

namespace srt {

void TimeSync::onUtcSecond(uint32_t unix_time) {
  last_unix_time_ = unix_time;
  has_utc_ = unix_time != 0;
}

void TimeSync::onPpsEdge(uint64_t monotonic_ms) {
  last_pps_ms_ = monotonic_ms;
  has_pps_ = true;
}

bool TimeSync::isSynced(uint64_t monotonic_ms, uint32_t timeout_ms) const {
  if (!has_utc_ || !has_pps_) {
    return false;
  }
  return monotonic_ms >= last_pps_ms_ && (monotonic_ms - last_pps_ms_) <= timeout_ms;
}

uint64_t TimeSync::gpsEpochMs(uint64_t monotonic_ms) const {
  if (!has_utc_ || !has_pps_ || monotonic_ms < last_pps_ms_) {
    return 0;
  }
  return (static_cast<uint64_t>(last_unix_time_) * 1000ULL) + (monotonic_ms - last_pps_ms_);
}

}  // namespace srt

