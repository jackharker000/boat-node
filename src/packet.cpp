#include "packet.h"

namespace srt {
namespace {

// Little-endian writers. We never memcpy the struct: the wire format is fixed
// and independent of the compiler's struct padding / host endianness.
void putU8(uint8_t *buf, size_t &off, uint8_t v) {
  buf[off++] = v;
}

void putU16(uint8_t *buf, size_t &off, uint16_t v) {
  buf[off++] = static_cast<uint8_t>(v & 0xFF);
  buf[off++] = static_cast<uint8_t>((v >> 8) & 0xFF);
}

void putU32(uint8_t *buf, size_t &off, uint32_t v) {
  buf[off++] = static_cast<uint8_t>(v & 0xFF);
  buf[off++] = static_cast<uint8_t>((v >> 8) & 0xFF);
  buf[off++] = static_cast<uint8_t>((v >> 16) & 0xFF);
  buf[off++] = static_cast<uint8_t>((v >> 24) & 0xFF);
}

uint16_t getU16(const uint8_t *buf, size_t &off) {
  const uint16_t v = static_cast<uint16_t>(buf[off]) |
                     (static_cast<uint16_t>(buf[off + 1]) << 8);
  off += 2;
  return v;
}

uint32_t getU32(const uint8_t *buf, size_t &off) {
  const uint32_t v = static_cast<uint32_t>(buf[off]) |
                     (static_cast<uint32_t>(buf[off + 1]) << 8) |
                     (static_cast<uint32_t>(buf[off + 2]) << 16) |
                     (static_cast<uint32_t>(buf[off + 3]) << 24);
  off += 4;
  return v;
}

}  // namespace

uint16_t crc16Ccitt(const uint8_t *data, size_t len) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < len; ++i) {
    crc ^= static_cast<uint16_t>(data[i]) << 8;
    for (uint8_t bit = 0; bit < 8; ++bit) {
      if (crc & 0x8000) {
        crc = static_cast<uint16_t>((crc << 1) ^ 0x1021);
      } else {
        crc = static_cast<uint16_t>(crc << 1);
      }
    }
  }
  return crc;
}

size_t encode(const UplinkPacket &packet, uint8_t *buf, size_t cap) {
  if (buf == nullptr || cap < kUplinkPacketSize) {
    return 0;
  }

  size_t off = 0;
  putU8(buf, off, packet.version);
  putU16(buf, off, packet.node_id);
  putU16(buf, off, packet.sequence);
  putU32(buf, off, static_cast<uint32_t>(packet.latitude_e7));
  putU32(buf, off, static_cast<uint32_t>(packet.longitude_e7));
  putU16(buf, off, packet.speed_cms);
  putU16(buf, off, packet.course_cdeg);
  putU16(buf, off, packet.battery_mv);
  putU32(buf, off, packet.gps_time);
  putU16(buf, off, packet.subsec_ms);
  putU8(buf, off, packet.flags);

  // off == kUplinkCrcOffset here.
  const uint16_t crc = crc16Ccitt(buf, kUplinkCrcOffset);
  putU16(buf, off, crc);
  return kUplinkPacketSize;  // off == kUplinkPacketSize
}

bool decode(const uint8_t *buf, size_t len, UplinkPacket &out) {
  if (buf == nullptr || len != kUplinkPacketSize) {
    return false;
  }

  const uint16_t expected = crc16Ccitt(buf, kUplinkCrcOffset);
  size_t crc_off = kUplinkCrcOffset;
  const uint16_t actual = getU16(buf, crc_off);
  if (expected != actual) {
    return false;
  }

  size_t off = 0;
  UplinkPacket p{};
  p.version = buf[off++];
  p.node_id = getU16(buf, off);
  p.sequence = getU16(buf, off);
  p.latitude_e7 = static_cast<int32_t>(getU32(buf, off));
  p.longitude_e7 = static_cast<int32_t>(getU32(buf, off));
  p.speed_cms = getU16(buf, off);
  p.course_cdeg = getU16(buf, off);
  p.battery_mv = getU16(buf, off);
  p.gps_time = getU32(buf, off);
  p.subsec_ms = getU16(buf, off);
  p.flags = buf[off++];

  out = p;
  return true;
}

}  // namespace srt
