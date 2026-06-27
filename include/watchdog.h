#pragma once

#include <stdint.h>

namespace srt {

// Hardware watchdog wrapper. begin() arms a timeout; feed() must be called more
// often than the timeout or the chip resets (recovering from a hang).
class Watchdog {
 public:
  void begin(uint32_t timeout_ms = 8000);
  void feed();
};

}  // namespace srt
