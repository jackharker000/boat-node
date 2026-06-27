#include "clock.h"

#ifdef ARDUINO
#include <Arduino.h>

namespace srt {

uint64_t MonotonicClock::nowMs() const { return millis(); }

}  // namespace srt
#endif
