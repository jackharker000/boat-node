#pragma once

#include <stddef.h>
#include <stdint.h>

namespace srt {

// Beacon protocol version. v2 adds a runtime slot-assignment table so the
// organiser can assign/reassign slots over the air without reflashing.
constexpr uint8_t kBeaconVersion = 2;

enum BeaconFlags : uint8_t {
  BEACON_FLAG_ARMED = 1 << 0,  // race is armed; nodes may transmit
};

// One node_id -> slot mapping inside the beacon's assignment table.
struct SlotAssignment {
  uint16_t node_id = 0;
  uint8_t slot = 0;
};

// Bound on the assignment table so beacon airtime stays sane (a full table is
// ~206 bytes ≈ ~330 ms at SF7/BW125 — fine for an infrequent base downlink).
constexpr uint8_t kBeaconMaxAssignments = 64;

// Base-station downlink beacon. It re-anchors every node's frame epoch to a
// common race reference, arms/disarms transmission, and assigns each node its
// TDMA slot. Little-endian, variable length = 14 + 3*assign_count bytes:
//
//   off       field           type  bytes
//   0         version         u8    1     = kBeaconVersion (2)
//   1         frame_epoch_ms  u64   8     common UTC-ms reference for frames
//   9         slot_count      u8    1     slots per frame
//   10        flags           u8    1     bit0 = armed
//   11        assign_count    u8    1     number of assignment entries (0..64)
//   12        entries         3*N         each: node_id u16 (LE) + slot u8
//   12+3N     crc             u16   2     CRC-16/CCITT-FALSE over bytes 0..12+3N-1
//
// The assignment table is authoritative: a node finds its node_id and adopts
// that slot; a node ABSENT from the table has no slot and must stay silent.
struct Beacon {
  uint8_t version = kBeaconVersion;
  uint64_t frame_epoch_ms = 0;
  uint8_t slot_count = 0;
  bool armed = false;
  uint8_t assign_count = 0;
  SlotAssignment assignments[kBeaconMaxAssignments] = {};

  // Find this node's assigned slot. Returns true (and sets out_slot) if present.
  bool slotForNode(uint16_t node_id, uint8_t &out_slot) const;

  // Append an assignment (for the base / tests). Returns false if full.
  bool addAssignment(uint16_t node_id, uint8_t slot);
};

constexpr size_t kBeaconHeaderSize = 12;  // version .. assign_count
constexpr size_t kBeaconCrcSize = 2;
constexpr size_t kBeaconMinSize = kBeaconHeaderSize + kBeaconCrcSize;  // 14 (0 entries)
constexpr size_t kBeaconMaxSize =
    kBeaconHeaderSize + (3u * kBeaconMaxAssignments) + kBeaconCrcSize;  // 206

// On-wire size for a beacon carrying `assign_count` entries.
constexpr size_t beaconSize(uint8_t assign_count) {
  return kBeaconHeaderSize + (3u * assign_count) + kBeaconCrcSize;
}

// Serialise/parse with a trailing CRC. encodeBeacon returns bytes written, or 0
// if cap is too small or assign_count exceeds the cap. decodeBeacon validates
// length (incl. the entry table) and CRC.
size_t encodeBeacon(const Beacon &beacon, uint8_t *buf, size_t cap);
bool decodeBeacon(const uint8_t *buf, size_t len, Beacon &out);

// Missed-beacon / epoch-trust policy.
//
// The frame epoch only stays trustworthy while beacons keep arriving. Given the
// monotonic time of the last VALID beacon, the current time, the base's beacon
// cadence, and how many consecutive misses to tolerate, returns whether the
// epoch is still fresh enough to transmit on. The caller must separately gate on
// "a beacon has ever been seen" — this never invents trust from nothing.
//
// Note: between beacons the slot clock is disciplined by the node's own GPS PPS
// (sub-millisecond vs UTC), NOT free-running on the MCU crystal, so inter-beacon
// drift is negligible against the guard band. This budget exists to stop
// transmitting on a possibly-stale ARMING/epoch, not to bound clock drift.
// See docs/tdma-timing.md.
bool beaconEpochFresh(uint64_t last_beacon_ms, uint64_t now_ms,
                      uint32_t beacon_interval_ms, uint8_t miss_budget);

}  // namespace srt
