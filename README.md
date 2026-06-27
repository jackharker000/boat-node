# Boat Node Firmware

ESP32 firmware for Sail Race Tracker boat nodes. Each node reads a GPS fix, disciplines timing from GPS UTC/PPS, and transmits over LoRa only inside its assigned TDMA slot.

The safety invariant is deliberately simple:

```text
fix_valid && time_synced && within_my_slot
```

If any part is false, the node stays silent.

## Layout

- `src/` - firmware modules and the Arduino entrypoint
- `include/` - shared headers
- `test/` - PlatformIO native tests for hardware-free logic
- `docs/` - field wiring, setup, and power-budget notes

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

