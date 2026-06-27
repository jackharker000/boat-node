#pragma once

#include <stddef.h>
#include <stdint.h>

namespace srt {

constexpr uint8_t kBeaconVersion = 1;

enum BeaconFlags : uint8_t {
  BEACON_FLAG_ARMED = 1 << 0,  // race is armed; nodes may transmit
};

// Base-station downlink beacon. It re-anchors every node's frame epoch to a
// common race reference and arms/disarms transmission. Little-endian, 13 bytes:
//
//   off  field           type  bytes
//   0    version         u8    1
//   1    frame_epoch_ms  u64   8   common UTC-ms reference for frame alignment
//   9    slot_count      u8    1   slots per frame (slot map size)
//   10   flags           u8    1   bit0 = armed
//   11   crc             u16   2   CRC-16/CCITT-FALSE over bytes 0..10
struct Beacon {
  uint8_t version = kBeaconVersion;
  uint64_t frame_epoch_ms = 0;
  uint8_t slot_count = 0;
  bool armed = false;
};

constexpr size_t kBeaconSize = 13;
constexpr size_t kBeaconCrcOffset = 11;

// Serialise/parse with a trailing CRC. encodeBeacon returns bytes written
// (kBeaconSize) or 0 if cap too small. decodeBeacon validates length + CRC.
size_t encodeBeacon(const Beacon &beacon, uint8_t *buf, size_t cap);
bool decodeBeacon(const uint8_t *buf, size_t len, Beacon &out);

}  // namespace srt
