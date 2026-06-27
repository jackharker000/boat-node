# Boat Node Firmware

ESP32 firmware for Sail Race Tracker boat nodes. Each node reads a GPS fix, disciplines timing from GPS UTC/PPS, and transmits over LoRa only inside its assigned TDMA slot.

The safety invariant is deliberately simple:

```text
fix_valid && time_synced && within_my_slot
```

If any part is false, the node stays silent.

## Timing model

Each boat owns one slot in a repeating TDMA frame. The slot is derived, never
hardcoded:

```text
slot_duration = ToA + 2*guard = 57 + 2*20 = 97 ms
frame         = 50 slots       = 4850 ms (~4.85 s)
```

The leading guard absorbs clock drift / propagation / Tx-Rx turnaround so a node
never starts before its slot; the trailing guard keeps the packet clear of the
next boat. See `docs/tdma-timing.md` for the single authoritative definition and
`PACKET_FORMAT.md` for the wire format and radio parameters.

## Layout

- `src/` - firmware modules and the Arduino entrypoint
- `include/` - shared headers
- `test/` - PlatformIO native tests for hardware-free logic
- `docs/` - field wiring, setup, power-budget, and TDMA timing notes
- `PACKET_FORMAT.md` - the cross-repo wire/CRC/sync-word contract
- `CHANGES.md` - what changed in this pass and what still needs hardware

## Build

```sh
pio run
```

## Test

```sh
pio test -e native
```

## Hardware Assumptions

- ESP32-class board
- SX1262 LoRa radio over SPI, preferably with TCXO
- u-blox GPS over UART
- GPS PPS wired to an interrupt-capable GPIO
- Battery divider wired to ADC

## License

Released under the MIT License. See [`LICENSE`](LICENSE).

