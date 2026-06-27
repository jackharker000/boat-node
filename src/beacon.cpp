#include "beacon.h"

#include "packet.h"  // crc16Ccitt

namespace srt {
namespace {

void putU8(uint8_t *buf, size_t &off, uint8_t v) { buf[off++] = v; }

void putU16(uint8_t *buf, size_t &off, uint16_t v) {
  buf[off++] = static_cast<uint8_t>(v & 0xFF);
  buf[off++] = static_cast<uint8_t>((v >> 8) & 0xFF);
}

void putU64(uint8_t *buf, size_t &off, uint64_t v) {
  for (int i = 0; i < 8; ++i) {
    buf[off++] = static_cast<uint8_t>((v >> (8 * i)) & 0xFF);
  }
}

uint16_t getU16(const uint8_t *buf, size_t &off) {
  const uint16_t v = static_cast<uint16_t>(buf[off]) |
                     (static_cast<uint16_t>(buf[off + 1]) << 8);
  off += 2;
  return v;
}

uint64_t getU64(const uint8_t *buf, size_t &off) {
  uint64_t v = 0;
  for (int i = 0; i < 8; ++i) {
    v |= static_cast<uint64_t>(buf[off++]) << (8 * i);
  }
  return v;
}

}  // namespace

bool Beacon::slotForNode(uint16_t node_id, uint8_t &out_slot) const {
  for (uint8_t i = 0; i < assign_count && i < kBeaconMaxAssignments; ++i) {
    if (assignments[i].node_id == node_id) {
      out_slot = assignments[i].slot;
      return true;
    }
  }
  return false;
}

bool Beacon::addAssignment(uint16_t node_id, uint8_t slot) {
  if (assign_count >= kBeaconMaxAssignments) {
    return false;
  }
  assignments[assign_count].node_id = node_id;
  assignments[assign_count].slot = slot;
  ++assign_count;
  return true;
}

size_t encodeBeacon(const Beacon &beacon, uint8_t *buf, size_t cap) {
  if (buf == nullptr || beacon.assign_count > kBeaconMaxAssignments) {
    return 0;
  }
  const size_t total = beaconSize(beacon.assign_count);
  if (cap < total) {
    return 0;
  }

  size_t off = 0;
  putU8(buf, off, beacon.version);
  putU64(buf, off, beacon.frame_epoch_ms);
  putU8(buf, off, beacon.slot_count);
  putU8(buf, off, beacon.armed ? BEACON_FLAG_ARMED : 0);
  putU8(buf, off, beacon.assign_count);
  for (uint8_t i = 0; i < beacon.assign_count; ++i) {
    putU16(buf, off, beacon.assignments[i].node_id);
    putU8(buf, off, beacon.assignments[i].slot);
  }

  // off == total - kBeaconCrcSize here.
  const uint16_t crc = crc16Ccitt(buf, off);
  putU16(buf, off, crc);
  return total;  // off == total
}

bool decodeBeacon(const uint8_t *buf, size_t len, Beacon &out) {
  if (buf == nullptr || len < kBeaconMinSize) {
    return false;
  }
  const uint8_t assign_count = buf[11];
  if (assign_count > kBeaconMaxAssignments) {
    return false;
  }
  if (len != beaconSize(assign_count)) {
    return false;
  }

  const size_t crc_pos = len - kBeaconCrcSize;
  const uint16_t expected = crc16Ccitt(buf, crc_pos);
  size_t crc_off = crc_pos;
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
  b.assign_count = buf[off++];
  for (uint8_t i = 0; i < assign_count; ++i) {
    b.assignments[i].node_id = getU16(buf, off);
    b.assignments[i].slot = buf[off++];
  }

  out = b;
  return true;
}

bool beaconEpochFresh(uint64_t last_beacon_ms, uint64_t now_ms,
                      uint32_t beacon_interval_ms, uint8_t miss_budget) {
  if (beacon_interval_ms == 0) {
    return false;  // no cadence defined -> cannot establish freshness
  }
  if (now_ms <= last_beacon_ms) {
    return true;  // last beacon is "now" (or clock skew) -> fresh
  }
  const uint64_t age = now_ms - last_beacon_ms;
  // Tolerate up to miss_budget consecutive missed beacons.
  const uint64_t limit = static_cast<uint64_t>(beacon_interval_ms) * miss_budget;
  return age <= limit;
}

}  // namespace srt
