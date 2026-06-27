#include "led.h"

namespace srt {

LedPattern ledPatternFor(NodeState state, bool fault) {
  if (fault) {
    return LedPattern{100, 100};  // fast blink overrides everything
  }
  switch (state) {
    case NodeState::Boot:
    case NodeState::SelfTest:
      return LedPattern{500, 500};
    case NodeState::AcquireGps:
      return LedPattern{100, 1900};
    case NodeState::SyncToFrame:
      return LedPattern{100, 400};
    case NodeState::Run:
      return LedPattern{1900, 100};
    case NodeState::SafeShutdown:
      return LedPattern{0, 1000};
  }
  return LedPattern{0, 1000};
}

bool ledOn(const LedPattern &pattern, uint32_t phase_ms) {
  if (pattern.on_ms == 0) {
    return false;
  }
  const uint16_t period = pattern.period();
  if (period == 0) {
    return true;  // on_ms > 0, off_ms == 0 -> solid on
  }
  return (phase_ms % period) < pattern.on_ms;
}

}  // namespace srt
