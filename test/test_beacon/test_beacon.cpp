#include <string.h>
#include <unity.h>

#include "beacon.h"

static srt::Beacon sampleBeacon() {
  srt::Beacon b{};
  b.version = srt::kBeaconVersion;
  b.frame_epoch_ms = 1751000000000ULL;  // a UTC-ms race reference
  b.slot_count = 50;
  b.armed = true;
  return b;
}

void test_beacon_round_trip() {
  const srt::Beacon in = sampleBeacon();
  uint8_t buf[srt::kBeaconSize];
  TEST_ASSERT_EQUAL_size_t(srt::kBeaconSize, srt::encodeBeacon(in, buf, sizeof(buf)));

  srt::Beacon out{};
  TEST_ASSERT_TRUE(srt::decodeBeacon(buf, sizeof(buf), out));
  TEST_ASSERT_EQUAL_UINT8(in.version, out.version);
  TEST_ASSERT_EQUAL_UINT64(in.frame_epoch_ms, out.frame_epoch_ms);
  TEST_ASSERT_EQUAL_UINT8(in.slot_count, out.slot_count);
  TEST_ASSERT_TRUE(out.armed);
}

void test_beacon_disarmed_flag() {
  srt::Beacon in = sampleBeacon();
  in.armed = false;
  uint8_t buf[srt::kBeaconSize];
  srt::encodeBeacon(in, buf, sizeof(buf));
  srt::Beacon out{};
  TEST_ASSERT_TRUE(srt::decodeBeacon(buf, sizeof(buf), out));
  TEST_ASSERT_FALSE(out.armed);
}

void test_beacon_corruption_rejected() {
  const srt::Beacon in = sampleBeacon();
  uint8_t buf[srt::kBeaconSize];
  srt::encodeBeacon(in, buf, sizeof(buf));
  for (size_t i = 0; i < srt::kBeaconSize; ++i) {
    uint8_t corrupt[srt::kBeaconSize];
    memcpy(corrupt, buf, sizeof(corrupt));
    corrupt[i] ^= 0x01;
    srt::Beacon out{};
    TEST_ASSERT_FALSE(srt::decodeBeacon(corrupt, sizeof(corrupt), out));
  }
}

void test_beacon_rejects_wrong_length() {
  const srt::Beacon in = sampleBeacon();
  uint8_t buf[srt::kBeaconSize];
  srt::encodeBeacon(in, buf, sizeof(buf));
  srt::Beacon out{};
  TEST_ASSERT_FALSE(srt::decodeBeacon(buf, srt::kBeaconSize - 1, out));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_beacon_round_trip);
  RUN_TEST(test_beacon_disarmed_flag);
  RUN_TEST(test_beacon_corruption_rejected);
  RUN_TEST(test_beacon_rejects_wrong_length);
  return UNITY_END();
}
