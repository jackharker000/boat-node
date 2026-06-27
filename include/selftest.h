#pragma once

#include <stdint.h>

namespace srt {

enum SelfTestFlags : uint8_t {
  SELFTEST_OK = 0,
  SELFTEST_GPS_FAULT = 1 << 0,
  SELFTEST_RADIO_FAULT = 1 << 1,
  SELFTEST_CONFIG_FAULT = 1 << 2,
  SELFTEST_BATTERY_FAULT = 1 << 3,
};

class SelfTest {
 public:
  uint8_t run();
};

}  // namespace srt

