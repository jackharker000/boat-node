#include <unity.h>

#include "tdma.h"

// Canonical configured slot: ToA=57, guard=20, 50 slots.
//   slot_duration = 57 + 2*20 = 97 ms
//   frame         = 50 * 97   = 4850 ms
static const uint32_t kToaMs = 57;
static const uint32_t kGuardMs = 20;
static const uint8_t kSlotCount = 50;

void test_rejects_invalid_schedule() {
  // slot_index out of range
  TEST_ASSERT_FALSE(srt::isScheduleValid(srt::TdmaSchedule{50, 50, kToaMs, kGuardMs}));
  // zero ToA leaves no airtime
  TEST_ASSERT_FALSE(srt::isScheduleValid(srt::TdmaSchedule{0, 50, 0, kGuardMs}));
  // zero guard offers no drift protection
  TEST_ASSERT_FALSE(srt::isScheduleValid(srt::TdmaSchedule{0, 50, kToaMs, 0}));
  // a sane schedule is accepted
  TEST_ASSERT_TRUE(srt::isScheduleValid(srt::TdmaSchedule{0, kSlotCount, kToaMs, kGuardMs}));
}

void test_derives_slot_duration() {
  const srt::TdmaSchedule schedule{0, kSlotCount, kToaMs, kGuardMs};
  // 57 + 2*20 = 97
  TEST_ASSERT_EQUAL_UINT32(97, srt::slotDurationMs(schedule));
}

void test_computes_frame_duration() {
  const srt::TdmaSchedule schedule{0, kSlotCount, kToaMs, kGuardMs};
  // 50 * 97 = 4850
  TEST_ASSERT_EQUAL_UINT32(4850, srt::frameDurationMs(schedule));
}

void test_computes_slot_window_with_guard() {
  const srt::TdmaSchedule schedule{3, kSlotCount, kToaMs, kGuardMs};
  const srt::SlotWindow window = srt::slotWindowFor(1000, 1300, schedule);

  TEST_ASSERT_EQUAL_UINT64(1000, window.frame_start_ms);
  TEST_ASSERT_EQUAL_UINT64(1291, window.slot_start_ms);  // 1000 + 3*97
  TEST_ASSERT_EQUAL_UINT64(1311, window.tx_open_ms);     // slot_start + guard
  TEST_ASSERT_EQUAL_UINT64(1368, window.tx_close_ms);    // slot_start + 97 - 20
  TEST_ASSERT_EQUAL_UINT32(57, window.toa_ms);
}

void test_wraps_to_current_frame() {
  const srt::TdmaSchedule schedule{0, kSlotCount, kToaMs, kGuardMs};
  // frame = 4850; (6000-1000)/4850 = 1 frame elapsed -> 1000 + 4850 = 5850
  TEST_ASSERT_EQUAL_UINT64(5850, srt::frameStartFor(1000, 6000, schedule));
}

void test_within_tx_window_start_decision() {
  const srt::TdmaSchedule schedule{0, kSlotCount, kToaMs, kGuardMs};
  const srt::SlotWindow window = srt::slotWindowFor(0, 0, schedule);
  // slot 0: tx_open=20, tx_close=77, toa=57
  TEST_ASSERT_EQUAL_UINT64(20, window.tx_open_ms);
  TEST_ASSERT_EQUAL_UINT64(77, window.tx_close_ms);

  TEST_ASSERT_FALSE(srt::isWithinTxWindow(19, window));  // before the slot opens
  TEST_ASSERT_TRUE(srt::isWithinTxWindow(20, window));   // open: 20+57=77 <= 77
  // One ms late: 21+57=78 > 77, the packet would overrun the guarded close.
  TEST_ASSERT_FALSE(srt::isWithinTxWindow(21, window));
}

// THE property that actually matters: with the real ToA, no boat's packet can
// run into the next boat's slot.  tx_start(n) + ToA <= slot_start(n+1).
void test_adjacent_slots_dont_overlap() {
  const uint64_t epoch = 1000;
  const uint64_t now = 1000;
  for (uint8_t n = 0; n + 1 < kSlotCount; ++n) {
    const srt::SlotWindow a = srt::slotWindowFor(
        epoch, now, srt::TdmaSchedule{n, kSlotCount, kToaMs, kGuardMs});
    const srt::SlotWindow b = srt::slotWindowFor(
        epoch, now, srt::TdmaSchedule{static_cast<uint8_t>(n + 1), kSlotCount, kToaMs, kGuardMs});

    // A packet begun at this slot's open finishes before the next slot starts,
    // with the trailing guard as margin.
    TEST_ASSERT_TRUE((a.tx_open_ms + kToaMs) <= b.slot_start_ms);
    // And it finishes at or before this slot's guarded close.
    TEST_ASSERT_TRUE((a.tx_open_ms + kToaMs) <= a.tx_close_ms);
    // The two slots are exactly one slot_duration apart.
    TEST_ASSERT_EQUAL_UINT64(97, b.slot_start_ms - a.slot_start_ms);
  }
}

// A 57 ms packet started at the window open completes within the guarded close.
void test_packet_fits_guarded_window() {
  const srt::TdmaSchedule schedule{7, kSlotCount, kToaMs, kGuardMs};
  const srt::SlotWindow w = srt::slotWindowFor(0, 0, schedule);
  const uint64_t completes_at = w.tx_open_ms + kToaMs;
  TEST_ASSERT_TRUE(completes_at <= w.tx_close_ms);
  // Strictly inside the next slot (trailing guard of 20 ms remains free).
  const uint64_t next_slot_start = w.slot_start_ms + 97;
  TEST_ASSERT_TRUE(completes_at + kGuardMs <= next_slot_start);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_rejects_invalid_schedule);
  RUN_TEST(test_derives_slot_duration);
  RUN_TEST(test_computes_frame_duration);
  RUN_TEST(test_computes_slot_window_with_guard);
  RUN_TEST(test_wraps_to_current_frame);
  RUN_TEST(test_within_tx_window_start_decision);
  RUN_TEST(test_adjacent_slots_dont_overlap);
  RUN_TEST(test_packet_fits_guarded_window);
  return UNITY_END();
}
