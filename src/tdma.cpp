#include "tdma.h"

namespace srt {

uint32_t slotDurationMs(const TdmaSchedule &schedule) {
  // slot = ToA + 2*guard. Derived in exactly one place.
  return schedule.toa_ms + (2u * schedule.guard_ms);
}

bool isScheduleValid(const TdmaSchedule &schedule) {
  if (schedule.slot_count == 0) {
    return false;
  }
  if (schedule.slot_index >= schedule.slot_count) {
    return false;
  }
  if (schedule.toa_ms == 0) {
    return false;
  }
  // A zero guard offers no drift/turnaround protection; reject it.
  if (schedule.guard_ms == 0) {
    return false;
  }
  return true;
}

uint32_t frameDurationMs(const TdmaSchedule &schedule) {
  return static_cast<uint32_t>(schedule.slot_count) * slotDurationMs(schedule);
}

uint64_t frameStartFor(uint64_t epoch_ms, uint64_t now_ms, const TdmaSchedule &schedule) {
  const uint32_t frame_ms = frameDurationMs(schedule);
  if (frame_ms == 0 || now_ms <= epoch_ms) {
    return epoch_ms;
  }
  const uint64_t frames_since_epoch = (now_ms - epoch_ms) / frame_ms;
  return epoch_ms + (frames_since_epoch * frame_ms);
}

SlotWindow slotWindowFor(uint64_t epoch_ms, uint64_t now_ms, const TdmaSchedule &schedule) {
  const uint64_t frame_start = frameStartFor(epoch_ms, now_ms, schedule);
  const uint32_t slot_duration = slotDurationMs(schedule);
  const uint64_t slot_start = frame_start +
                              (static_cast<uint64_t>(schedule.slot_index) * slot_duration);

  SlotWindow window{};
  window.frame_start_ms = frame_start;
  window.slot_start_ms = slot_start;
  window.tx_open_ms = slot_start + schedule.guard_ms;
  window.tx_close_ms = slot_start + slot_duration - schedule.guard_ms;
  window.toa_ms = schedule.toa_ms;
  return window;
}

bool isWithinTxWindow(uint64_t now_ms, const SlotWindow &window) {
  if (now_ms < window.tx_open_ms) {
    return false;
  }
  // The whole packet (now + ToA) must finish at or before the guarded close.
  return (now_ms + window.toa_ms) <= window.tx_close_ms;
}

}  // namespace srt
