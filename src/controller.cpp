#include "controller.h"

namespace srt {

NodeController::NodeController(const NodeConfig &cfg)
    : cfg_(cfg),
      schedule_{cfg.slot_index, cfg.slot_count, cfg.toa_ms, cfg.guard_ms} {}

ControllerOutput NodeController::tick(const ControllerInput &in) {
  ControllerOutput out{};

  // Critical battery overrides every state: fail silent, ask the glue to power
  // down rather than transmit unreliable data on the shared radio.
  if (in.critical_battery) {
    state_ = NodeState::SafeShutdown;
    out.state = state_;
    out.safe_shutdown = true;
    return out;
  }

  // Leaving SafeShutdown only once the battery is no longer critical (handled
  // above) — restart acquisition from scratch.
  if (state_ == NodeState::SafeShutdown) {
    state_ = NodeState::AcquireGps;
  }

  // Glue normally jumps straight to AcquireGps via beginAcquire(); treat the
  // pre-timing states defensively.
  if (state_ == NodeState::Boot || state_ == NodeState::SelfTest) {
    state_ = NodeState::AcquireGps;
  }

  // The two preconditions the timing states block on. A usable fix gives us a
  // position; PPS/UTC sync gives us a disciplined clock. Both are required to
  // ever transmit, and losing either drops us back.
  const bool acquired = in.fix_usable && in.pps_synced;

  switch (state_) {
    case NodeState::AcquireGps:
      // Never leave Acquire without BOTH a valid fix and PPS.
      if (acquired) {
        state_ = NodeState::SyncToFrame;
      }
      break;

    case NodeState::SyncToFrame:
      if (!acquired) {
        state_ = NodeState::AcquireGps;  // lost fix/PPS -> re-acquire, TX off
      } else if (in.epoch_valid) {
        state_ = NodeState::Run;  // never leave Sync without a frame epoch
      }
      break;

    case NodeState::Run:
      if (!acquired) {
        state_ = NodeState::AcquireGps;  // lost fix/PPS -> drop back, TX off
      } else if (!in.epoch_valid) {
        state_ = NodeState::SyncToFrame;  // lost epoch -> re-sync, TX off
      } else {
        runDecision(in, out);  // the only place TX can happen
      }
      break;

    default:
      state_ = NodeState::AcquireGps;
      break;
  }

  out.state = state_;
  return out;
}

void NodeController::runDecision(const ControllerInput &in, ControllerOutput &out) {
  // No slot assigned (absent from the beacon's slot map) -> no slot to be
  // "within", so within_my_slot is false. Never guess a slot: stay silent.
  if (!in.slot_assigned) {
    return;
  }

  // Resolve this tick's schedule from the base ToA/guard plus the runtime slot
  // assignment (slot_index, and slot_count if the beacon overrides it).
  TdmaSchedule sched = schedule_;
  sched.slot_index = in.slot_index;
  if (in.slot_count != 0) {
    sched.slot_count = in.slot_count;
  }
  if (!isScheduleValid(sched)) {
    return;  // an out-of-range assignment is never transmitted on
  }

  const SlotWindow window = slotWindowFor(in.frame_epoch_ms, in.utc_ms, sched);
  const uint32_t frame_ms = frameDurationMs(sched);

  // Sleep hint: wake just before this node's slot opens. The latest moment a
  // packet may still START this frame is tx_close - ToA (== tx_open for the
  // ToA+2*guard slot); if we are already past it, target the next frame.
  const uint64_t latest_start =
      (window.tx_close_ms >= window.toa_ms) ? (window.tx_close_ms - window.toa_ms) : 0;
  uint64_t target_open = window.tx_open_ms;
  if (in.utc_ms > latest_start) {
    target_open += frame_ms;
  }
  if (target_open > in.utc_ms) {
    const uint64_t delta = target_open - in.utc_ms;
    if (delta > kWakeMarginMs) {
      out.sleep = true;
      // UTC and monotonic advance together, so a UTC delta is a monotonic delta.
      out.sleep_until_ms = in.now_ms + (delta - kWakeMarginMs);
    }
  }

  // THE safety invariant, enforced in exactly one place:
  //   fix_valid && time_synced && within_my_slot
  const bool invariant =
      in.fix_usable && in.pps_synced && isWithinTxWindow(in.utc_ms, window);
  if (!invariant) {
    return;  // any part false -> stay silent
  }

  out.tx_enabled = true;

  // Low (non-critical) battery: halve the TX rate by skipping odd frames.
  if (in.low_battery && frame_ms > 0) {
    const uint64_t frame_index = (in.utc_ms - in.frame_epoch_ms) / frame_ms;
    if ((frame_index % 2u) != 0u) {
      return;  // conserve power this frame
    }
  }

  out.transmit = true;
  out.packet = buildPacket(in);
}

UplinkPacket NodeController::buildPacket(const ControllerInput &in) {
  UplinkPacket p{};
  p.version = kPacketVersion;
  p.node_id = cfg_.node_id;
  p.sequence = sequence_++;
  p.latitude_e7 = in.fix.latitude_e7;
  p.longitude_e7 = in.fix.longitude_e7;
  p.speed_cms = in.fix.speed_cms;
  p.course_cdeg = in.fix.course_cdeg;
  p.battery_mv = in.battery_mv;
  p.gps_time = in.fix.unix_time;

  // Sub-second from the PPS-disciplined clock at the fix instant (now - age).
  uint64_t fix_ms = in.utc_ms;
  if (fix_ms >= in.fix.age_ms) {
    fix_ms -= in.fix.age_ms;
  }
  p.subsec_ms = static_cast<uint16_t>(fix_ms % 1000u);

  uint8_t flags = PACKET_FLAG_FIX_VALID;  // only built when a fix is usable
  if (in.low_battery) {
    flags |= PACKET_FLAG_LOW_BATTERY;
  }
  if (selftest_flags_ != SELFTEST_OK_VALUE) {
    flags |= PACKET_FLAG_SELFTEST_FAULT;
  }
  p.flags = flags;
  return p;
}

}  // namespace srt
