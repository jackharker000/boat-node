#pragma once

#include <stdint.h>

#include "controller.h"  // NodeState

namespace srt {

// A status-LED blink pattern: on for on_ms, then off for off_ms, repeating.
// on_ms == 0 -> always off; off_ms == 0 (with on_ms > 0) -> always on.
struct LedPattern {
  uint16_t on_ms;
  uint16_t off_ms;
  uint16_t period() const { return static_cast<uint16_t>(on_ms + off_ms); }
};

// Map the node state (plus a fault override) to a distinct blink pattern so an
// operator can read the unit's status at a glance. Documented in
// docs/field-setup.md.
//
//   fault        : fast blink      (100/100)  — something is wrong
//   Boot/SelfTest: even blink      (500/500)  — starting up
//   AcquireGps   : brief blip      (100/1900) — searching for fix/PPS
//   SyncToFrame  : quick blips     (100/400)  — have fix, waiting for epoch
//   Run          : near-solid      (1900/100) — synced, transmitting in slot
//   SafeShutdown : off             (0/1000)   — powered down on critical battery
LedPattern ledPatternFor(NodeState state, bool fault);

// True if the LED should be lit at phase_ms into the pattern's period.
bool ledOn(const LedPattern &pattern, uint32_t phase_ms);

}  // namespace srt
