#include <string.h>
#include <unity.h>

#include "packet.h"

static srt::UplinkPacket samplePacket() {
  srt::UplinkPacket p{};
  p.version = srt::kPacketVersion;
  p.node_id = 0x1234;
  p.sequence = 0xABCD;
  p.latitude_e7 = -417123456;   // ~ -41.7123456 deg (Wellington-ish)
  p.longitude_e7 = 1748765432;  // ~ 174.8765432 deg
  p.speed_cms = 532;
  p.course_cdeg = 18000;
  p.battery_mv = 3987;
  p.gps_time = 1751000000;  // some UTC second
  p.subsec_ms = 750;
  p.flags = srt::PACKET_FLAG_FIX_VALID | srt::PACKET_FLAG_LOW_BATTERY;
  return p;
}

// CRC-16/CCITT-FALSE standard check vector.
void test_crc_known_vector() {
  const uint8_t check[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
  TEST_ASSERT_EQUAL_HEX16(0x29B1, srt::crc16Ccitt(check, sizeof(check)));
}

void test_encode_size_and_layout() {
  const srt::UplinkPacket p = samplePacket();
  uint8_t buf[64];
  memset(buf, 0xAA, sizeof(buf));

  const size_t n = srt::encode(p, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_size_t(srt::kUplinkPacketSize, n);
  TEST_ASSERT_EQUAL_size_t(28, n);

  // Spot-check a few little-endian fields at their documented offsets.
  TEST_ASSERT_EQUAL_UINT8(srt::kPacketVersion, buf[0]);
  TEST_ASSERT_EQUAL_UINT8(0x34, buf[1]);  // node_id low byte
  TEST_ASSERT_EQUAL_UINT8(0x12, buf[2]);  // node_id high byte
  TEST_ASSERT_EQUAL_UINT8(0xCD, buf[3]);  // sequence low byte
  TEST_ASSERT_EQUAL_UINT8(0xAB, buf[4]);  // sequence high byte
}

void test_encode_rejects_small_buffer() {
  const srt::UplinkPacket p = samplePacket();
  uint8_t small[srt::kUplinkPacketSize - 1];
  TEST_ASSERT_EQUAL_size_t(0, srt::encode(p, small, sizeof(small)));
}

void test_round_trip_equals_original() {
  const srt::UplinkPacket in = samplePacket();
  uint8_t buf[srt::kUplinkPacketSize];
  TEST_ASSERT_EQUAL_size_t(srt::kUplinkPacketSize, srt::encode(in, buf, sizeof(buf)));

  srt::UplinkPacket out{};
  TEST_ASSERT_TRUE(srt::decode(buf, sizeof(buf), out));

  TEST_ASSERT_EQUAL_UINT8(in.version, out.version);
  TEST_ASSERT_EQUAL_UINT16(in.node_id, out.node_id);
  TEST_ASSERT_EQUAL_UINT16(in.sequence, out.sequence);
  TEST_ASSERT_EQUAL_INT32(in.latitude_e7, out.latitude_e7);
  TEST_ASSERT_EQUAL_INT32(in.longitude_e7, out.longitude_e7);
  TEST_ASSERT_EQUAL_UINT16(in.speed_cms, out.speed_cms);
  TEST_ASSERT_EQUAL_UINT16(in.course_cdeg, out.course_cdeg);
  TEST_ASSERT_EQUAL_UINT16(in.battery_mv, out.battery_mv);
  TEST_ASSERT_EQUAL_UINT32(in.gps_time, out.gps_time);
  TEST_ASSERT_EQUAL_UINT16(in.subsec_ms, out.subsec_ms);
  TEST_ASSERT_EQUAL_UINT8(in.flags, out.flags);
}

void test_negative_longitude_round_trips() {
  srt::UplinkPacket in = samplePacket();
  in.latitude_e7 = -900000000;   // -90 deg
  in.longitude_e7 = -1800000000; // -180 deg
  uint8_t buf[srt::kUplinkPacketSize];
  srt::encode(in, buf, sizeof(buf));
  srt::UplinkPacket out{};
  TEST_ASSERT_TRUE(srt::decode(buf, sizeof(buf), out));
  TEST_ASSERT_EQUAL_INT32(in.latitude_e7, out.latitude_e7);
  TEST_ASSERT_EQUAL_INT32(in.longitude_e7, out.longitude_e7);
}

// Flip a single bit anywhere in the payload -> CRC must reject it.
void test_corruption_rejected_by_crc() {
  const srt::UplinkPacket in = samplePacket();
  uint8_t buf[srt::kUplinkPacketSize];
  srt::encode(in, buf, sizeof(buf));

  for (size_t i = 0; i < srt::kUplinkPacketSize; ++i) {
    uint8_t corrupted[srt::kUplinkPacketSize];
    memcpy(corrupted, buf, sizeof(corrupted));
    corrupted[i] ^= 0x01;  // flip one bit
    srt::UplinkPacket out{};
    TEST_ASSERT_FALSE(srt::decode(corrupted, sizeof(corrupted), out));
  }
}

void test_decode_rejects_wrong_length() {
  const srt::UplinkPacket in = samplePacket();
  uint8_t buf[srt::kUplinkPacketSize];
  srt::encode(in, buf, sizeof(buf));
  srt::UplinkPacket out{};
  TEST_ASSERT_FALSE(srt::decode(buf, srt::kUplinkPacketSize - 1, out));
  TEST_ASSERT_FALSE(srt::decode(buf, 0, out));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_crc_known_vector);
  RUN_TEST(test_encode_size_and_layout);
  RUN_TEST(test_encode_rejects_small_buffer);
  RUN_TEST(test_round_trip_equals_original);
  RUN_TEST(test_negative_longitude_round_trips);
  RUN_TEST(test_corruption_rejected_by_crc);
  RUN_TEST(test_decode_rejects_wrong_length);
  return UNITY_END();
}
