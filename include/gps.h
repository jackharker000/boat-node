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
  void poll();
  bool latestUsableFix(GpsFix &fix) const;

 private:
  GpsFix latest_{};
};

}  // namespace srt

