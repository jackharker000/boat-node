#include <unity.h>

#include "tdma.h"

void test_rejects_invalid_guard() {
  const srt::TdmaSchedule schedule{0, 50, 77, 39};
  TEST_ASSERT_FALSE(srt::isScheduleValid(schedule));
}

void test_computes_frame_duration() {
  const srt::TdmaSchedule schedule{0, 50, 77, 20};
  TEST_ASSERT_EQUAL_UINT32(3850, srt::frameDurationMs(schedule));
}

void test_computes_slot_window_with_guard() {
  const srt::TdmaSchedule schedule{3, 50, 77, 20};
  const srt::SlotWindow window = srt::slotWindowFor(1000, 1300, schedule);

  TEST_ASSERT_EQUAL_UINT64(1000, window.frame_start_ms);
  TEST_ASSERT_EQUAL_UINT64(1231, window.slot_start_ms);
  TEST_ASSERT_EQUAL_UINT64(1251, window.tx_open_ms);
  TEST_ASSERT_EQUAL_UINT64(1288, window.tx_close_ms);
}

void test_wraps_to_current_frame() {
  const srt::TdmaSchedule schedule{0, 50, 77, 20};
  TEST_ASSERT_EQUAL_UINT64(4850, srt::frameStartFor(1000, 5000, schedule));
}

void test_tx_window_is_half_open() {
  const srt::SlotWindow window{1000, 1231, 1251, 1288};
  TEST_ASSERT_FALSE(srt::isWithinTxWindow(1250, window));
  TEST_ASSERT_TRUE(srt::isWithinTxWindow(1251, window));
  TEST_ASSERT_TRUE(srt::isWithinTxWindow(1287, window));
  TEST_ASSERT_FALSE(srt::isWithinTxWindow(1288, window));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_rejects_invalid_guard);
  RUN_TEST(test_computes_frame_duration);
  RUN_TEST(test_computes_slot_window_with_guard);
  RUN_TEST(test_wraps_to_current_frame);
  RUN_TEST(test_tx_window_is_half_open);
  return UNITY_END();
}

