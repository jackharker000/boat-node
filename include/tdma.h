#pragma once

#include <stdint.h>

namespace srt {

struct TdmaSchedule {
  uint8_t slot_index = 0;
  uint8_t slot_count = 50;
  uint32_t slot_duration_ms = 77;
  uint32_t guard_ms = 20;
};

struct SlotWindow {
  uint64_t frame_start_ms = 0;
  uint64_t slot_start_ms = 0;
  uint64_t tx_open_ms = 0;
  uint64_t tx_close_ms = 0;
};

uint32_t frameDurationMs(const TdmaSchedule &schedule);
uint64_t frameStartFor(uint64_t epoch_ms, uint64_t now_ms, const TdmaSchedule &schedule);
SlotWindow slotWindowFor(uint64_t epoch_ms, uint64_t now_ms, const TdmaSchedule &schedule);
bool isWithinTxWindow(uint64_t now_ms, const SlotWindow &window);
bool isScheduleValid(const TdmaSchedule &schedule);

}  // namespace srt

