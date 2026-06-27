#include <unity.h>

#include "gps.h"

void test_rejects_no_fix() {
  srt::GpsFix fix{};
  fix.type = srt::FixType::None;
  fix.unix_time = 1;
  fix.satellites = 10;
  fix.hdop = 1.0f;

  TEST_ASSERT_FALSE(srt::isFixUsable(fix, srt::FixQualityThresholds{}));
}

void test_rejects_stale_fix() {
  srt::GpsFix fix{};
  fix.type = srt::FixType::Fix3D;
  fix.unix_time = 1;
  fix.satellites = 10;
  fix.hdop = 1.0f;
  fix.age_ms = 2000;

  TEST_ASSERT_FALSE(srt::isFixUsable(fix, srt::FixQualityThresholds{}));
}

void test_accepts_good_3d_fix() {
  srt::GpsFix fix{};
  fix.type = srt::FixType::Fix3D;
  fix.unix_time = 1;
  fix.satellites = 7;
  fix.hdop = 1.4f;
  fix.age_ms = 100;

  TEST_ASSERT_TRUE(srt::isFixUsable(fix, srt::FixQualityThresholds{}));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_rejects_no_fix);
  RUN_TEST(test_rejects_stale_fix);
  RUN_TEST(test_accepts_good_3d_fix);
  return UNITY_END();
}

