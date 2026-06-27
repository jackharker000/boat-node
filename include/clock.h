#pragma once

#include <stdint.h>

namespace srt {

// Injectable monotonic time source. The run-loop decision logic never calls
// millis() directly; it reads time through a Clock (on hardware) or has time
// fed in as data (in unit tests), so the TX decision is testable off-hardware.
class Clock {
 public:
  virtual ~Clock() = default;
  virtual uint64_t nowMs() const = 0;
};

#ifdef ARDUINO
// millis()-backed clock for the firmware build.
class MonotonicClock : public Clock {
 public:
  uint64_t nowMs() const override;
};
#endif

// Deterministic clock for tests; the run loop can be stepped time by time.
class FakeClock : public Clock {
 public:
  explicit FakeClock(uint64_t start_ms = 0) : now_ms_(start_ms) {}
  uint64_t nowMs() const override { return now_ms_; }
  void set(uint64_t ms) { now_ms_ = ms; }
  void advance(uint64_t delta_ms) { now_ms_ += delta_ms; }

 private:
  uint64_t now_ms_ = 0;
};

}  // namespace srt
