#include "beacon.h"

#include "packet.h"  // crc16Ccitt

namespace srt {
namespace {

void putU8(uint8_t *buf, size_t &off, uint8_t v) { buf[off++] = v; }

void putU64(uint8_t *buf, size_t &off, uint64_t v) {
  for (int i = 0; i < 8; ++i) {
    buf[off++] = static_cast<uint8_t>((v >> (8 * i)) & 0xFF);
  }
}

uint64_t getU64(const uint8_t *buf, size_t &off) {
  uint64_t v = 0;
  for (int i = 0; i < 8; ++i) {
    v |= static_cast<uint64_t>(buf[off++]) << (8 * i);
  }
  return v;
}

uint16_t getU16(const uint8_t *buf, size_t &off) {
  const uint16_t v = static_cast<uint16_t>(buf[off]) |
                     (static_cast<uint16_t>(buf[off + 1]) << 8);
  off += 2;
  return v;
}

}  // namespace

size_t encodeBeacon(const Beacon &beacon, uint8_t *buf, size_t cap) {
  if (buf == nullptr || cap < kBeaconSize) {
    return 0;
  }
  size_t off = 0;
  putU8(buf, off, beacon.version);
  putU64(buf, off, beacon.frame_epoch_ms);
  putU8(buf, off, beacon.slot_count);
  putU8(buf, off, beacon.armed ? BEACON_FLAG_ARMED : 0);

  const uint16_t crc = crc16Ccitt(buf, kBeaconCrcOffset);
  buf[off++] = static_cast<uint8_t>(crc & 0xFF);
  buf[off++] = static_cast<uint8_t>((crc >> 8) & 0xFF);
  return kBeaconSize;
}

bool decodeBeacon(const uint8_t *buf, size_t len, Beacon &out) {
  if (buf == nullptr || len != kBeaconSize) {
    return false;
  }
  const uint16_t expected = crc16Ccitt(buf, kBeaconCrcOffset);
  size_t crc_off = kBeaconCrcOffset;
  const uint16_t actual = getU16(buf, crc_off);
  if (expected != actual) {
    return false;
  }

  size_t off = 0;
  Beacon b{};
  b.version = buf[off++];
  b.frame_epoch_ms = getU64(buf, off);
  b.slot_count = buf[off++];
  const uint8_t flags = buf[off++];
  b.armed = (flags & BEACON_FLAG_ARMED) != 0;

  out = b;
  return true;
}

}  // namespace srt
