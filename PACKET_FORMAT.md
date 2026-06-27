# srt-protocol wire format

This document is the **single source of truth** for the over-the-air contract
between the boat nodes, the base receiver, and the gateway. Any change here is
a breaking change and must be mirrored in every repository that builds or parses
these frames (boat-node firmware, base-receiver firmware, gateway).

The firmware never transmits raw struct memory. Frames are a defined
little-endian byte sequence produced by `srt::encode()` and parsed by
`srt::decode()` (see `include/packet.h`, `src/packet.cpp`).

## Radio parameters

These must match exactly on both ends or the link silently fails (the receiver
hears nothing and reports no error).

| Parameter      | Value                      |
|----------------|----------------------------|
| Region         | AS923-NZ (~923.2–924.8 MHz) |
| Default freq   | 923.2 MHz                  |
| Spreading      | SF7                        |
| Bandwidth      | 125 kHz                    |
| Coding rate    | 4/5                        |
| Preamble       | 8 symbols                  |
| Sync word      | `0x12`                     |
| CRC (LoRa PHY) | on                         |

**Sync word `0x12`** is the value LoRaWAN reserves for *private* networks. This
is a deliberate point-to-point (non-LoRaWAN) link, so `0x12` is an acceptable
choice — but it is a hard contract: the base receiver MUST configure the
identical sync word. A mismatch is invisible (no packets, no error). It is set
in `RadioConfig::sync_word` (`include/config.h`) and applied in
`RadioDriver::begin()`.

The application-layer CRC below is independent of, and additional to, the LoRa
PHY CRC. The PHY CRC guards the radio link; the application CRC guards the
end-to-end contract through any store-and-forward hop.

## Uplink packet (version 1)

Total length: **28 bytes**, little-endian. The trailing 2-byte CRC covers
bytes `0..25` (everything before the CRC).

| Offset | Field          | Type | Bytes | Notes                                   |
|-------:|----------------|------|------:|-----------------------------------------|
| 0      | `version`      | u8   | 1     | Protocol version, currently `1`         |
| 1      | `node_id`      | u16  | 2     | Stable per-unit id                      |
| 3      | `sequence`     | u16  | 2     | Per-node uplink counter, wraps          |
| 5      | `latitude_e7`  | i32  | 4     | Degrees × 1e7 (signed)                  |
| 9      | `longitude_e7` | i32  | 4     | Degrees × 1e7 (signed)                  |
| 13     | `speed_cms`    | u16  | 2     | Ground speed, cm/s                      |
| 15     | `course_cdeg`  | u16  | 2     | Course over ground, centidegrees (0..35999) |
| 17     | `battery_mv`   | u16  | 2     | Battery, millivolts                     |
| 19     | `gps_time`     | u32  | 4     | UTC **seconds** since Unix epoch        |
| 23     | `subsec_ms`    | u16  | 2     | Sub-second component, `0..999` ms       |
| 25     | `flags`        | u8   | 1     | See flag bits below                     |
| 26     | `crc`          | u16  | 2     | CRC-16/CCITT-FALSE over bytes `0..25`   |

Full timestamp (milliseconds since Unix epoch) = `gps_time * 1000 + subsec_ms`.

### Sequence wrap and gateway dedup

`sequence` is a per-node `uint16` counter that wraps `65535 → 0`. The dedup key
is `(node_id, sequence)`, so the gateway must treat the sequence as **cyclic**,
not monotonic: after `65535` the next value is `0`, and that is a new packet, not
a replay. Compare with wrap-aware arithmetic — e.g. treat `b` as newer than `a`
when `(uint16_t)(b - a)` is small and non-zero (a forward window), rather than
`b > a`. At ~1 uplink per 4.85 s frame the counter wraps about every ~3.7 days,
so a receiver also keys on `gps_time` to disambiguate across a wrap after a long
outage. Nothing in the firmware special-cases the boundary — the counter just
wraps (covered by `test_sequence_wraps_at_u16_boundary`).

### Timestamp resolution rationale

A plain 1 Hz `uint32` second count is too coarse for a ~2 Hz replay tracker —
two fixes inside the same second become unorderable. The two standard fixes are
(a) widen the time field to `uint64` ms-since-epoch (8 bytes) or (b) keep the
documented 4-byte UTC-second field and append a small sub-second field. We chose
**(b)**: `gps_time` (u32 seconds) + `subsec_ms` (u16) = 6 time bytes versus 8 for
a `uint64`, and it leaves the UTC-second field — which the receiver/gateway key
on — semantically unchanged. `subsec_ms` is naturally available from the
PPS-disciplined clock (`TimeSync::gpsEpochMs() % 1000`).

### Flag bits

| Bit | Name                          | Meaning                              |
|----:|-------------------------------|--------------------------------------|
| 0   | `PACKET_FLAG_FIX_VALID`       | GPS fix met quality thresholds       |
| 1   | `PACKET_FLAG_LOW_BATTERY`     | Battery below the low threshold      |
| 2   | `PACKET_FLAG_SELFTEST_FAULT`  | Power-on self-test reported a fault  |

## Downlink beacon (version 2)

The base station periodically transmits a beacon (same radio parameters and
sync word as the uplink). It is the **runtime authority** for frame timing and
slot assignment. **The base firmware MUST mirror this layout** — a mismatch is a
silent failure. Little-endian, variable length = `14 + 3*assign_count` bytes:

| Offset    | Field            | Type | Bytes        | Notes                                    |
|----------:|------------------|------|-------------:|------------------------------------------|
| 0         | `version`        | u8   | 1            | Beacon protocol version, currently `2`   |
| 1         | `frame_epoch_ms` | u64  | 8            | Common UTC-ms reference for frame alignment |
| 9         | `slot_count`     | u8   | 1            | Slots per frame                          |
| 10        | `flags`          | u8   | 1            | bit0 = armed                             |
| 11        | `assign_count`   | u8   | 1            | Number of slot-assignment entries (0..64) |
| 12        | `assignments`    | —    | 3·N          | N entries: `node_id` u16 (LE) + `slot` u8 |
| 12 + 3N   | `crc`            | u16  | 2            | CRC-16/CCITT-FALSE over bytes `0 .. 12+3N-1` |

### Slot assignment (v2)

`slot_index` is **not** a compile-time constant. The beacon's assignment table
is authoritative:

- A node finds its own `node_id` in the table and adopts the paired `slot`,
  setting its TDMA `slot_index` at runtime.
- A node **absent** from the table has **no assigned slot** and must **not
  transmit** — it never guesses a slot. This is how the organiser prevents slot
  collisions across the fleet: the table is the single source of slot truth.
- The table is capped at 64 entries (`kBeaconMaxAssignments`) to bound beacon
  airtime; a full 64-entry beacon is 206 bytes (~330 ms at SF7/BW125). For a
  50-boat fleet the beacon is ~164 bytes (~270 ms). The base sends it
  infrequently (default every ~2 s), so this is acceptable downlink airtime.

Design choice (a) — an authoritative `node_id → slot` map — was chosen over (b)
beacon-carried *reassignments only*, because it keeps slot truth in one place
(the base) and makes "absent → silent" unambiguous. NVS provisioning (see
`docs/field-setup.md`) supplies the node's **identity** (`node_id`); the beacon
supplies its **slot**.

### Beacon flag bits

| Bit | Name                | Meaning                                  |
|----:|---------------------|------------------------------------------|
| 0   | `BEACON_FLAG_ARMED` | Race is armed; assigned nodes may transmit |

## CRC-16

Both the uplink packet and the beacon use the same CRC.

- Algorithm: **CRC-16/CCITT-FALSE**
- Polynomial: `0x1021`
- Init: `0xFFFF`
- Input reflection: none
- Output reflection: none
- Final XOR: `0x0000`
- Check value: `crc16Ccitt("123456789") == 0x29B1`

The CRC is the trailing 2 bytes, stored little-endian, over all preceding bytes.
`decode()` rejects an uplink whose length is not 28 bytes or whose CRC mismatches;
`decodeBeacon()` rejects a beacon whose length is not `14 + 3*assign_count`, whose
`assign_count` exceeds 64, or whose CRC mismatches.

## Airtime note

The TDMA slot is sized from a configured time-on-air (`NodeConfig::toa_ms`,
default 57 ms — the nominal SF7/BW125/CR4-5 figure for a ~20-byte payload). The
real 28-byte frame is larger than 20 bytes, so its measured airtime is somewhat
higher (~62 ms by the LoRa airtime formula). Because the slot is *derived*
(`slot_duration = toa_ms + 2*guard_ms`), the correct production step is to set
`toa_ms` to the measured/computed airtime for this exact payload; the slot and
frame lengths follow automatically with no other edits. See `include/tdma.h`.
