# CHANGES

Summary of the rebuild passes on the `boat-node` firmware, and an honest account
of what is real, what is compile-verified only, and what still needs hardware.

---

# Pass 2 — fleet-deployability gaps

Closes the gaps that stopped the firmware being deployable across a real 50-boat
fleet. `pio test -e native` is **58/58** green; `pio run -e esp32dev` links
(Flash ~66% with Wi-Fi/OTA). Existing contracts preserved: the safety invariant
stays enforced in one place (`runDecision`); the wire format stays the single
source of truth in `PACKET_FORMAT.md`; the slot stays derived.

### 1. Over-the-air slot assignment (critical)
- Beacon **v2**: variable-length frame carrying an authoritative `node_id → slot`
  table (≤64 entries) plus epoch/slot_count/armed. The node adopts the slot the
  beacon assigns it and is **silent if absent** from the table — it never guesses
  a slot. Out-of-range assignments are also rejected. `PACKET_FORMAT.md` documents
  v2 as a base-firmware contract.

### 2. NVS config + dock provisioning (critical)
- The same binary runs on every boat: per-unit `node_id`/slot/region/freq/vbat
  live in **NVS** (Arduino Preferences), loaded at boot. A **pure provisioning
  parser** (`set/show/save`, validated) drives a dock serial console. Identity is
  NVS; slot is the beacon's (item 1).

### 3. Missed-beacon policy + epoch trust (high)
- `beaconEpochFresh()` distrusts the epoch after `beacon_miss_budget` missed
  beacons → controller drops to `SyncToFrame`, TX off. **Removed the epoch-0
  fallback**: a node never transmits on a self-invented frame alignment. Drift
  analysis (PPS disciplines the slot clock between beacons) in
  `docs/tdma-timing.md`. Beacon RX moved off blocking `receive()` to a bounded
  `startReceive()`+DIO1 window (compile-only).

### 4. OTA firmware update (high)
- Dock Wi-Fi OTA with **A/B partitions** (`default.csv`) and **rollback**:
  `confirmBootOrRollback()` commits a pending image only if it boots healthy,
  else the bootloader reverts. `otaAcceptImage()` is the unit-tested decision.
  Images go over Wi-Fi/USB only, never LoRa. Authenticity relies on **Secure Boot
  V2 + signed images** at the bootloader (documented).

### 5. Diagnostics + status LED (medium)
- Pure `formatDiagnostics()` status line (`diag` command + ~10 s heartbeat) and a
  pure `ledPatternFor()/ledOn()` LED state machine driving distinct blink
  patterns per state. Patterns documented in `docs/field-setup.md`.

### 6. Robustness (medium)
- **Sequence wrap:** unit-tested `65535 → 0`; gateway dedup over cyclic
  `(node_id, sequence)` documented in `PACKET_FORMAT.md`.
- **Brown-out:** detector left enabled (never disabled) for a clean reset; a
  brown-out reset is surfaced on boot.
- **Battery calibration:** `battery_scale_milli` (set via `vbat_cal`) replaces the
  hardcoded 2:1 divider; calibration routine in `docs/field-setup.md`.
- **Fix quality:** genuine 2D/3D parsed from the **GSA** sentence — the
  "enough sats == 3D" carry-over is gone (a 2D-only fix is now rejected).

### Pass-2 new tests (native)
beacon slot-map round-trip + lookup + "absent → no TX", controller adopt/absent/
out-of-range slot, epoch staleness + re-anchor, 7 provisioning parse/validate
cases, OTA accept rule, LED/diagnostics formatting, and the sequence-wrap test.

### Pass-2 still hardware-only (not verified in CI)
- **Beacon RX window** (`startReceive()`+DIO1) and the **bounded-window timing** —
  compiles, needs a radio to verify.
- **OTA/rollback/Secure Boot** — bootloader/hardware-dependent; only the pure
  decision and compilation are exercised. Rollback needs a bootloader built with
  `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`; image signing needs Secure Boot V2.
- **GSA 2D/3D** parsing — depends on the module emitting GSA (u-blox default);
  not exercisable in CI.
- **Battery ADC scaling** and **brown-out threshold** — per-board calibration.
- The **base firmware** must mirror the v2 beacon layout + sync word `0x12`.

---

# Pass 1 — initial rebuild

## What changed

### 1. TDMA slot/guard timing model (critical)
- Redefined the slot as `slot_duration = ToA + 2*guard` (57 + 2·20 = **97 ms**,
  50-slot frame = **4850 ms**) instead of bracketing a window the whole packet
  had to fit inside (the old 77 − 2·20 = 37 ms window a 57 ms packet overran).
- `ToA`, `guard`, `slot_count` are config inputs; `slot_duration`/`frame` are
  **derived** in one place (`slotDurationMs`/`frameDurationMs`). No file
  hardcodes a contradictory slot length anymore.
- TX start opens at `slot_start + guard`; the packet must complete by the
  guarded close `slot_start + slot_duration − guard`. `isWithinTxWindow` now
  checks `now + ToA ≤ guarded close`, so a started packet can't overrun.
- New tests: adjacent slots don't overlap given the real ToA, and a 57 ms
  packet started at window open fits the guarded window. Old tests that
  enshrined the 37 ms bug were corrected.
- One definition across `config.h`, `tdma.cpp`, tests, `docs/tdma-timing.md`,
  `PACKET_FORMAT.md`, README, and `docs/power-budget.md`.

### 2. srt-protocol packet (critical)
- `src/packet.cpp` now produces a defined **28-byte little-endian** frame with
  explicit offsets and a trailing CRC; struct memory is never transmitted.
- `encode()`/`decode()` validate length and CRC. CRC-16/CCITT-FALSE
  (poly 0x1021, init 0xFFFF, check 0x29B1).
- `gps_time` kept as u32 UTC seconds; added `subsec_ms` (u16, 0..999) so a
  ~2 Hz replay tracker keeps sub-second ordering without widening to a uint64
  ms-since-epoch. Rationale documented in `packet.h` and `PACKET_FORMAT.md`.
- `PACKET_FORMAT.md` is the single cross-repo source of truth (layout, CRC,
  radio params, sync word).
- New tests: CRC check vector, layout, round-trip, negative coords, single-bit
  corruption rejection, length validation.

### 3. Real timing source — `frame_epoch_ms` is no longer 0 (critical)
- `gps.cpp` parses NMEA via TinyGPSPlus and exposes whole-second UTC.
- `main.cpp` attaches a PPS interrupt (ISR stamps `millis()`, loop feeds
  `TimeSync::onPpsEdge`) and feeds GPS UTC to `TimeSync::onUtcSecond`.
- The slot timebase is the PPS-disciplined UTC clock (`TimeSync::gpsEpochMs`);
  `frame_epoch_ms` comes from that and is re-anchored by the base beacon. The
  hardcoded `0` is gone.
- `RadioDriver::receiveBeaconWindow()` decodes a beacon (`beacon.{h,cpp}`) and
  is polled every ~2 s; a valid beacon updates the frame epoch and armed flag.
- The clock is injectable (`clock.h`): the run-loop TX decision takes time as
  data, so it is unit-tested off-hardware.

### 4. State machine + safety policies (significant)
- `NodeController` (`controller.{h,cpp}`) makes `AcquireGps` and `SyncToFrame`
  **blocking**: never leaves Acquire without a usable fix AND PPS, never leaves
  Sync without a frame epoch, and drops back (TX disabled) on any loss.
- The safety invariant `fix_valid && time_synced && within_my_slot` is enforced
  in exactly one place (`runDecision`).
- `selftest.run()` result is captured and raises `PACKET_FLAG_SELFTEST_FAULT`.
- `PowerManager`: battery thresholds, low-battery TX-rate halving, critical
  battery safe-shutdown (deep sleep), and `sleepUntil()` to wake just before the
  slot. `Watchdog` uses `esp_task_wdt` to reset on hang.
- 14 controller tests cover transitions, the invariant, fault/battery policies,
  the sleep hint, and the sequence counter.

### 5. RadioLib + SX1262 (significant)
- `RadioDriver::begin()/transmit()/receiveBeaconWindow()` drive the SX1262 over
  RadioLib (TCXO, the config freq/SF/BW/CR/preamble/sync word) and report
  RSSI/SNR. `transmit()` encodes via the packet codec.
- Sync word `0x12` (LoRaWAN-private) is documented in `PACKET_FORMAT.md` as a
  hard contract the base receiver must match.

### 6. Cleanups
- Added `LICENSE` (MIT) and referenced it in the README.
- `lib_deps` (RadioLib, TinyGPSPlus) scoped to `esp32dev`; the `native` env is
  hermetic (`test_build_src = yes`, no Arduino deps).
- `isConfigSane()` sanity-checks `max_fix_age_ms` against the derived frame
  duration (must sit between the GPS update interval and one frame).
- `.gitignore` now excludes `__MACOSX/` (and `.DS_Store`) so macOS archive
  cruft can't be committed.
- Both build envs standardized on C++17.

## Verification

- `pio test -e native` → **36/36 pass** (tdma, packet, beacon, controller, gps),
  including the required new tests: slot non-overlap with real ToA, packet
  encode/decode round-trip, and CRC-corruption rejection.
- `pio run -e esp32dev` → **links a valid image** (Flash 25.8%, RAM 7.5%) against
  the ESP32 Arduino core + RadioLib 7.7.1 + TinyGPSPlus. The hardware paths
  therefore compile; they are not functionally exercised in CI.

## Still stubbed / needs hardware (not claimed as verified)

These compile against the real framework/libraries but **cannot be functionally
tested in CI** (no radio, GPS, or PPS in the runner). Treat them as unproven
until bench-tested:

- **Radio TX/RX** (`radio.cpp`, `#ifdef ARDUINO`): real SX1262 begin/transmit
  and RSSI/SNR are wired but never keyed on real RF here. The beacon RX is a
  blocking single-shot `receive()`; bounding it to an exact `duration_ms`
  window (non-blocking `startReceive()` + DIO1 deadline) is a hardware-side
  refinement.
- **GPS fix type** (`gps.cpp`): TinyGPSPlus does not expose the GGA fix-quality
  field, so true 2D/3D cannot be read. A valid location with enough satellites
  is treated as a 3D fix; `isFixUsable()` still gates on satellites/HDOP/age.
  Parsing GGA fix-quality for genuine 2D/3D is a follow-up.
- **PPS↔NMEA second association** (`timesync`/`main`): the ±1 s alignment
  between the PPS edge and the NMEA second it belongs to needs on-hardware
  calibration; the current model assumes the latest UTC second corresponds to
  the latest PPS edge.
- **Power/ADC/sleep** (`power.cpp`): the battery divider ratio and ADC scaling
  are nominal (12-bit, 2:1 divider) and need per-board calibration; light/deep
  sleep is wired but unmeasured.
- **Airtime**: `toa_ms = 57` is the nominal 20-byte figure. The real 28-byte
  frame is ~62 ms; set `toa_ms` from the measured airtime in production and the
  slot/frame re-derive automatically.

## Cross-repo / out of scope here

- The **base receiver** and **gateway** must mirror `PACKET_FORMAT.md` (byte
  layout, CRC-16/CCITT-FALSE, sync word `0x12`). A silent sync-word or layout
  mismatch means "nothing received, no error". This repo can't enforce that.
- The task referenced `REBUILD_PLAN.md` / `FIRMWARE_BOAT_NODE_PLAN.md`; those
  files are **not present** in the provided repository. The canonical slot
  definition now lives in `docs/tdma-timing.md` (+ code + `PACKET_FORMAT.md`).
