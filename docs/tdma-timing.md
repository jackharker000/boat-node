# TDMA timing — the one slot definition

This is the single, authoritative definition of the slot. `include/config.h`,
`src/tdma.cpp`, the tests, and the other docs all derive from these numbers;
nothing hardcodes a contradictory value.

> Note: the task referenced `REBUILD_PLAN.md` / `FIRMWARE_BOAT_NODE_PLAN.md`,
> but those files are not present in this repository. This document is the
> canonical slot definition they would have held; keep it in sync with the
> code, not the other way around.

## Model

```
slot_duration = ToA + 2 * guard
frame         = slot_count * slot_duration
```

| Quantity        | Source                     | Value (default) |
|-----------------|----------------------------|----------------:|
| ToA             | `NodeConfig::toa_ms`       | 57 ms           |
| guard           | `NodeConfig::guard_ms`     | 20 ms           |
| slot_count      | `NodeConfig::slot_count`   | 50              |
| **slot_duration** | derived (`slotDurationMs`) | **97 ms**     |
| **frame**       | derived (`frameDurationMs`)| **4850 ms**     |

ToA, guard and slot_count are the only inputs. `slot_duration` is **derived**
in exactly one place (`srt::slotDurationMs`), so the 97 ms / 4.85 s numbers can
never drift out of sync with the inputs.

## Why not the old model

The previous scaffold applied the guard to *both* ends of a fixed 77 ms slot,
leaving a usable TX window of `77 − 2·20 = 37 ms`. A 57 ms packet cannot start
and finish inside 37 ms, so every transmission overran into the next boat's
slot. The guard's real job is to absorb clock drift + propagation + Tx/Rx
turnaround at the **start** of the slot (plus trailing margin), not to bracket a
window the whole packet must fit inside.

## The window

```
|<-- guard 20 -->|<------- ToA 57 ------->|<-- guard 20 -->|
^slot_start      ^tx_open                 ^tx_close        ^next slot_start
   (= +0)          (= +20)                  (= +77)          (= +97)
```

- **tx_open** = `slot_start + guard` — the earliest a packet may *begin*.
- **tx_close** = `slot_start + slot_duration − guard` — the packet (ToA) must
  *complete* at or before here (the guarded close).
- A packet begun at `tx_open` finishes at `tx_open + ToA = tx_close`, leaving
  the full trailing guard (20 ms) before the next slot. Adjacent slots therefore
  never overlap: `tx_open(n) + ToA ≤ slot_start(n+1)`.

The start window is intentionally narrow ("wide enough only to begin the
packet"); the node wakes just before `tx_open` (see `PowerManager::sleepUntil`)
and transmits at the slot open. If it wakes too late to still complete by
`tx_close`, it stays silent for that frame (fail silent).

## Properties under test (`test/test_tdma`)

- `slot_duration == 97`, `frame == 4850` (derivation).
- `test_adjacent_slots_dont_overlap`: with the real ToA, `tx_open(n) + ToA ≤
  slot_start(n+1)` for every slot.
- `test_packet_fits_guarded_window`: a 57 ms packet started at `tx_open`
  completes by `tx_close`, with the trailing guard still free.

## Production note on airtime

`toa_ms = 57` is the nominal SF7/BW125/CR4-5 airtime for a ~20-byte payload. The
real 28-byte uplink (see `PACKET_FORMAT.md`) is closer to ~62 ms. Because the
slot is derived, the correct production step is to set `toa_ms` to the
measured/computed airtime for the exact payload; `slot_duration` and `frame`
follow with no other edits.
