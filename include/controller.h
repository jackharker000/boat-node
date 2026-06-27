#pragma once

#include <stdint.h>

#include "config.h"
#include "gps.h"
#include "packet.h"
#include "tdma.h"

namespace srt {

// States the plan calls for. Boot and SelfTest are driven by the hardware glue
// (they perform driver init / power-on self-test); the controller owns the
// timing-critical states and never leaves a state until its real condition is
// met, and drops back the moment a precondition is lost.
enum class NodeState : uint8_t {
  Boot,
  SelfTest,
  AcquireGps,    // blocks until a usable fix AND PPS/UTC sync
  SyncToFrame,   // blocks until a frame epoch is established
  Run,           // transmits inside the assigned slot only
  SafeShutdown,  // critical battery: power down rather than transmit
};

// Everything the decision logic needs, sampled by the glue each tick. Time is
// injected (now_ms monotonic, utc_ms PPS-disciplined) rather than read from
// millis() inside the controller, so the run-loop TX decision is unit-testable.
struct ControllerInput {
  uint64_t now_ms = 0;          // monotonic ms (millis) — sleep scheduling
  uint64_t utc_ms = 0;          // PPS-disciplined UTC ms — slot timebase
  bool pps_synced = false;      // UTC + PPS present and fresh
  bool fix_usable = false;      // a quality GPS fix is available
  GpsFix fix{};                 // latest fix (meaningful iff fix_usable)
  bool epoch_valid = false;     // frame epoch established (beacon, armed, fresh)
  uint64_t frame_epoch_ms = 0;  // common UTC frame reference

  // Runtime slot assignment, resolved by the glue from the beacon's slot map
  // (or provisioning). A node with no assignment has no slot and stays silent.
  bool slot_assigned = false;
  uint8_t slot_index = 0;       // this node's slot (valid iff slot_assigned)
  uint8_t slot_count = 0;       // slots per frame (0 -> use compiled default)

  uint16_t battery_mv = 0;
  bool low_battery = false;      // reduce TX rate
  bool critical_battery = false; // stop TX, request shutdown
};

struct ControllerOutput {
  NodeState state = NodeState::AcquireGps;
  bool tx_enabled = false;       // safety invariant currently satisfied
  bool transmit = false;         // send `packet` now
  UplinkPacket packet{};         // valid iff transmit
  bool safe_shutdown = false;    // glue should power down
  bool sleep = false;            // glue may sleep until sleep_until_ms
  uint64_t sleep_until_ms = 0;   // monotonic wake target (just before slot)
};

class NodeController {
 public:
  explicit NodeController(const NodeConfig &cfg);

  // Captured power-on self-test result; a non-OK value raises
  // PACKET_FLAG_SELFTEST_FAULT on every uplink.
  void setSelfTestFlags(uint8_t flags) { selftest_flags_ = flags; }

  // Glue enters the timing state machine here after Boot + SelfTest.
  void beginAcquire() { state_ = NodeState::AcquireGps; }

  NodeState state() const { return state_; }
  uint16_t sequence() const { return sequence_; }

#ifndef ARDUINO
  // Test seam: seed the sequence counter to exercise the u16 wrap boundary.
  void setSequenceForTest(uint16_t s) { sequence_ = s; }
#endif

  // Advance the state machine one tick and return the resulting decision.
  ControllerOutput tick(const ControllerInput &in);

 private:
  void runDecision(const ControllerInput &in, ControllerOutput &out);
  UplinkPacket buildPacket(const ControllerInput &in);

  const NodeConfig &cfg_;
  TdmaSchedule schedule_;
  NodeState state_ = NodeState::AcquireGps;
  uint16_t sequence_ = 0;
  uint8_t selftest_flags_ = SELFTEST_OK_VALUE;

  static constexpr uint8_t SELFTEST_OK_VALUE = 0;
  static constexpr uint32_t kWakeMarginMs = 5;  // wake this early before a slot
};

}  // namespace srt
