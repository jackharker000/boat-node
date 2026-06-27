#pragma once

#include <stdint.h>

namespace srt {

class PowerManager {
 public:
  void begin();
  uint16_t batteryMillivolts() const;
  bool isLowBattery() const;
};

}  // namespace srt

