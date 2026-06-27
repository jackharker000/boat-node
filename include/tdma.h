#pragma once

#include <stdint.h>

namespace srt {

// TDMA timing model
// -----------------
// Each boat owns one slot in a repeating frame. The slot is sized around the
// packet's time-on-air (ToA) plus a guard band on each end:
//
//   slot_duration = ToA + 2 * guard
//
// The leading guard absorbs clock drift + propagation + Tx/Rx turnaround so a
// node never starts *before* its slot really begins; the trailing guard is
// margin so the packet always finishes before the next boat's slot opens.
//
//   |<-- guard -->|<------- ToA ------->|<-- guard -->|
//   ^slot_start   ^tx_open              ^tx_close     ^next slot_start
//
// A node may *begin* transmitting at tx_open (= slot_start + guard); the packet
// then occupies ToA and must COMPLETE at or before tx_close
// (= slot_start + slot_duration - guard). Because slot_duration = ToA + 2*guard,
// a packet started at tx_open finishes exactly at tx_close, leaving the full
// trailing guard before the following slot — so adjacent slots never overlap.
struct TdmaSchedule {
  uint8_t slot_index = 0;
  uint8_t slot_count = 50;
  uint32_t toa_ms = 57;    // packet time-on-air (config input, not derived)
  uint32_t guard_ms = 20;  // per-end guard (config input, not derived)
};

struct SlotWindow {
  uint64_t frame_start_ms = 0;
  uint64_t slot_start_ms = 0;
  uint64_t tx_open_ms = 0;   // earliest a packet may BEGIN (slot_start + guard)
  uint64_t tx_close_ms = 0;  // packet must COMPLETE by here (slot_start + slot_duration - guard)
  uint32_t toa_ms = 0;       // carried so the within-window check knows the airtime
};

// Derived slot duration: ToA + 2*guard. This is the single source of truth;
// nothing should hardcode a contradictory slot length.
uint32_t slotDurationMs(const TdmaSchedule &schedule);
uint32_t frameDurationMs(const TdmaSchedule &schedule);
uint64_t frameStartFor(uint64_t epoch_ms, uint64_t now_ms, const TdmaSchedule &schedule);
SlotWindow slotWindowFor(uint64_t epoch_ms, uint64_t now_ms, const TdmaSchedule &schedule);

// True if a packet of toa_ms may be STARTED at now_ms: the window is open and
// the packet would still complete at or before the guarded close.
bool isWithinTxWindow(uint64_t now_ms, const SlotWindow &window);

bool isScheduleValid(const TdmaSchedule &schedule);

}  // namespace srt
