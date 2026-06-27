#pragma once

#include <stdint.h>

namespace srt {

class TimeSync {
 public:
  void onUtcSecond(uint32_t unix_time);
  void onPpsEdge(uint64_t monotonic_ms);
  bool isSynced(uint64_t monotonic_ms, uint32_t timeout_ms) const;
  uint64_t gpsEpochMs(uint64_t monotonic_ms) const;

 private:
  uint32_t last_unix_time_ = 0;
  uint64_t last_pps_ms_ = 0;
  bool has_utc_ = false;
  bool has_pps_ = false;
};

}  // namespace srt

