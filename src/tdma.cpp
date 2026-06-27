#include "tdma.h"

namespace srt {

bool isScheduleValid(const TdmaSchedule &schedule) {
  if (schedule.slot_count == 0) {
    return false;
  }
  if (schedule.slot_index >= schedule.slot_count) {
    return false;
  }
  if (schedule.slot_duration_ms == 0) {
    return false;
  }
  if (schedule.guard_ms * 2 >= schedule.slot_duration_ms) {
    return false;
  }
  return true;
}

uint32_t frameDurationMs(const TdmaSchedule &schedule) {
  return static_cast<uint32_t>(schedule.slot_count) * schedule.slot_duration_ms;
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
  const uint64_t slot_start = frame_start +
                              (static_cast<uint64_t>(schedule.slot_index) * schedule.slot_duration_ms);

  SlotWindow window{};
  window.frame_start_ms = frame_start;
  window.slot_start_ms = slot_start;
  window.tx_open_ms = slot_start + schedule.guard_ms;
  window.tx_close_ms = slot_start + schedule.slot_duration_ms - schedule.guard_ms;
  return window;
}

bool isWithinTxWindow(uint64_t now_ms, const SlotWindow &window) {
  return now_ms >= window.tx_open_ms && now_ms < window.tx_close_ms;
}

}  // namespace srt

