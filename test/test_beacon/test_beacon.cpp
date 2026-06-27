#include <string.h>
#include <unity.h>

#include "beacon.h"

static srt::Beacon sampleBeacon() {
  srt::Beacon b{};
  b.version = srt::kBeaconVersion;
  b.frame_epoch_ms = 1751000000000ULL;  // a UTC-ms race reference
  b.slot_count = 50;
  b.armed = true;
  b.addAssignment(7, 0);
  b.addAssignment(12, 5);
  b.addAssignment(99, 49);
  return b;
}

void test_beacon_round_trip_with_slot_map() {
  const srt::Beacon in = sampleBeacon();
  uint8_t buf[srt::kBeaconMaxSize];
  const size_t n = srt::encodeBeacon(in, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_size_t(srt::beaconSize(3), n);  // 14 + 3*3 = 23

  srt::Beacon out{};
  TEST_ASSERT_TRUE(srt::decodeBeacon(buf, n, out));
  TEST_ASSERT_EQUAL_UINT8(in.version, out.version);
  TEST_ASSERT_EQUAL_UINT64(in.frame_epoch_ms, out.frame_epoch_ms);
  TEST_ASSERT_EQUAL_UINT8(in.slot_count, out.slot_count);
  TEST_ASSERT_TRUE(out.armed);
  TEST_ASSERT_EQUAL_UINT8(3, out.assign_count);
  TEST_ASSERT_EQUAL_UINT16(12, out.assignments[1].node_id);
  TEST_ASSERT_EQUAL_UINT8(5, out.assignments[1].slot);
}

void test_beacon_slot_lookup() {
  const srt::Beacon b = sampleBeacon();
  uint8_t slot = 255;
  TEST_ASSERT_TRUE(b.slotForNode(12, slot));
  TEST_ASSERT_EQUAL_UINT8(5, slot);
  TEST_ASSERT_TRUE(b.slotForNode(99, slot));
  TEST_ASSERT_EQUAL_UINT8(49, slot);
  // A node not in the table has no assignment.
  TEST_ASSERT_FALSE(b.slotForNode(1234, slot));
}

void test_beacon_empty_assignments_round_trip() {
  srt::Beacon in{};
  in.frame_epoch_ms = 42;
  in.slot_count = 50;
  in.armed = false;
  uint8_t buf[srt::kBeaconMaxSize];
  const size_t n = srt::encodeBeacon(in, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_size_t(srt::kBeaconMinSize, n);  // 14
  srt::Beacon out{};
  TEST_ASSERT_TRUE(srt::decodeBeacon(buf, n, out));
  TEST_ASSERT_EQUAL_UINT8(0, out.assign_count);
  TEST_ASSERT_FALSE(out.armed);
  uint8_t slot = 0;
  TEST_ASSERT_FALSE(out.slotForNode(7, slot));
}

void test_beacon_disarmed_flag() {
  srt::Beacon in = sampleBeacon();
  in.armed = false;
  uint8_t buf[srt::kBeaconMaxSize];
  const size_t n = srt::encodeBeacon(in, buf, sizeof(buf));
  srt::Beacon out{};
  TEST_ASSERT_TRUE(srt::decodeBeacon(buf, n, out));
  TEST_ASSERT_FALSE(out.armed);
}

void test_beacon_corruption_rejected() {
  const srt::Beacon in = sampleBeacon();
  uint8_t buf[srt::kBeaconMaxSize];
  const size_t n = srt::encodeBeacon(in, buf, sizeof(buf));
  for (size_t i = 0; i < n; ++i) {
    uint8_t corrupt[srt::kBeaconMaxSize];
    memcpy(corrupt, buf, n);
    corrupt[i] ^= 0x01;
    srt::Beacon out{};
    TEST_ASSERT_FALSE(srt::decodeBeacon(corrupt, n, out));
  }
}

void test_beacon_rejects_wrong_length() {
  const srt::Beacon in = sampleBeacon();
  uint8_t buf[srt::kBeaconMaxSize];
  const size_t n = srt::encodeBeacon(in, buf, sizeof(buf));
  srt::Beacon out{};
  TEST_ASSERT_FALSE(srt::decodeBeacon(buf, n - 1, out));  // truncated
  TEST_ASSERT_FALSE(srt::decodeBeacon(buf, 0, out));
  // A length implying a different assign_count than the byte says is rejected.
  TEST_ASSERT_FALSE(srt::decodeBeacon(buf, n + 3, out));
}

// Missed-beacon / epoch-trust budget. interval 2000, budget 3 -> tolerate
// up to 6000 ms since the last valid beacon.
void test_beacon_epoch_freshness() {
  TEST_ASSERT_TRUE(srt::beaconEpochFresh(1000, 1000, 2000, 3));   // just seen
  TEST_ASSERT_TRUE(srt::beaconEpochFresh(1000, 4000, 2000, 3));   // age 3000 < limit
  TEST_ASSERT_TRUE(srt::beaconEpochFresh(1000, 7000, 2000, 3));   // age 6000 == limit
  TEST_ASSERT_FALSE(srt::beaconEpochFresh(1000, 7001, 2000, 3));  // age 6001 -> stale
  TEST_ASSERT_FALSE(srt::beaconEpochFresh(1000, 1000, 0, 3));     // no cadence
  TEST_ASSERT_TRUE(srt::beaconEpochFresh(5000, 4000, 2000, 3));   // clock skew -> fresh
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_beacon_round_trip_with_slot_map);
  RUN_TEST(test_beacon_slot_lookup);
  RUN_TEST(test_beacon_empty_assignments_round_trip);
  RUN_TEST(test_beacon_disarmed_flag);
  RUN_TEST(test_beacon_corruption_rejected);
  RUN_TEST(test_beacon_rejects_wrong_length);
  RUN_TEST(test_beacon_epoch_freshness);
  return UNITY_END();
}
