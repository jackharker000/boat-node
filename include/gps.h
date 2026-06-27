#pragma once

#include <stdint.h>

#include "config.h"

namespace srt {

enum class FixType : uint8_t {
  None = 0,
  Fix2D = 2,
  Fix3D = 3,
};

struct GpsFix {
  int32_t latitude_e7 = 0;
  int32_t longitude_e7 = 0;
  uint16_t speed_cms = 0;
  uint16_t course_cdeg = 0;
  uint32_t unix_time = 0;
  uint32_t age_ms = 0;
  uint8_t satellites = 0;
  float hdop = 99.9f;
  FixType type = FixType::None;
};

bool isFixUsable(const GpsFix &fix, const FixQualityThresholds &thresholds);

class GpsDriver {
 public:
  void begin();
  void poll();  // drain the UART, parse NMEA, update latest_
  bool latestUsableFix(GpsFix &fix) const;

  // Whole-second UTC of the most recent fix (0 if none yet). Fed to TimeSync so
  // the disciplined clock has an absolute reference.
  uint32_t latestUnixTime() const { return latest_.unix_time; }

#ifndef ARDUINO
  // Test seam: inject a fix in native builds (no UART to parse there).
  void setLatestForTest(const GpsFix &fix) { latest_ = fix; }
#endif

 private:
  GpsFix latest_{};
};

}  // namespace srt

