#pragma once

#include <stdint.h>

namespace srt {

constexpr uint8_t kPacketVersion = 1;

enum PacketFlags : uint8_t {
  PACKET_FLAG_FIX_VALID = 1 << 0,
  PACKET_FLAG_LOW_BATTERY = 1 << 1,
  PACKET_FLAG_SELFTEST_FAULT = 1 << 2,
};

struct UplinkPacket {
  uint8_t version = kPacketVersion;
  uint16_t node_id = 0;
  uint16_t sequence = 0;
  int32_t latitude_e7 = 0;
  int32_t longitude_e7 = 0;
  uint16_t speed_cms = 0;
  uint16_t course_cdeg = 0;
  uint16_t battery_mv = 0;
  uint32_t gps_time = 0;
  uint8_t flags = 0;
};

}  // namespace srt

