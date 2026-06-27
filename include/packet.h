#pragma once

#include <stddef.h>
#include <stdint.h>

namespace srt {

constexpr uint8_t kPacketVersion = 1;

enum PacketFlags : uint8_t {
  PACKET_FLAG_FIX_VALID = 1 << 0,
  PACKET_FLAG_LOW_BATTERY = 1 << 1,
  PACKET_FLAG_SELFTEST_FAULT = 1 << 2,
};

// srt-protocol uplink, version 1.
//
// This is the cross-boundary wire contract shared with the base receiver and
// gateway, so it is a DEFINED little-endian byte sequence, never raw struct
// memory. The authoritative layout and CRC live in PACKET_FORMAT.md; the
// offsets below must match that document exactly.
//
//   off  field        type  bytes
//   0    version      u8    1
//   1    node_id      u16   2
//   3    sequence     u16   2
//   5    latitude_e7  i32   4
//   9    longitude_e7 i32   4
//   13   speed_cms    u16   2
//   15   course_cdeg  u16   2
//   17   battery_mv   u16   2
//   19   gps_time     u32   4   (UTC seconds since Unix epoch)
//   23   subsec_ms    u16   2   (0..999, sub-second precision)
//   25   flags        u8    1
//   26   crc          u16   2   (CRC-16/CCITT-FALSE over bytes 0..25)
//   ---------------------------------
//   total 28 bytes
struct UplinkPacket {
  uint8_t version = kPacketVersion;
  uint16_t node_id = 0;
  uint16_t sequence = 0;
  int32_t latitude_e7 = 0;
  int32_t longitude_e7 = 0;
  uint16_t speed_cms = 0;
  uint16_t course_cdeg = 0;
  uint16_t battery_mv = 0;
  uint32_t gps_time = 0;    // UTC seconds since Unix epoch
  // Sub-second component (0..999 ms). A plain 1 Hz uint32 second count loses
  // ordering for a ~2 Hz replay tracker; rather than widen gps_time to a
  // uint64 ms-since-epoch (8 bytes), we keep the documented 4-byte UTC-second
  // field and append 2 bytes of millisecond precision (6 time bytes vs 8).
  // Full timestamp = gps_time * 1000 + subsec_ms.
  uint16_t subsec_ms = 0;
  uint8_t flags = 0;
};

// On-wire size of an encoded UplinkPacket, including the trailing CRC.
constexpr size_t kUplinkPacketSize = 28;
constexpr size_t kUplinkCrcOffset = 26;

// CRC-16/CCITT-FALSE: polynomial 0x1021, init 0xFFFF, no input/output
// reflection, no final XOR. Check("123456789") == 0x29B1.
uint16_t crc16Ccitt(const uint8_t *data, size_t len);

// Serialise into buf (little-endian) with a trailing CRC. Returns the number
// of bytes written (kUplinkPacketSize) on success, or 0 if cap is too small.
size_t encode(const UplinkPacket &packet, uint8_t *buf, size_t cap);

// Parse and validate len and CRC. Returns false (leaving out untouched) if the
// length is wrong or the CRC does not match. Does not require a particular
// version so the caller can decide how to handle other versions.
bool decode(const uint8_t *buf, size_t len, UplinkPacket &out);

}  // namespace srt
