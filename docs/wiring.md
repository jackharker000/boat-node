# Wiring

Initial pin assignments live in `include/config.h` and should be verified against the selected ESP32 + SX1262 board before hardware bring-up.

| Signal | Default GPIO | Notes |
|---|---:|---|
| GPS RX | 16 | ESP32 receives from GPS TX |
| GPS TX | 17 | ESP32 transmits to GPS RX |
| GPS PPS | 34 | Interrupt-capable input, no internal pull-up |
| LoRa NSS | 5 | SPI chip select |
| LoRa DIO1 | 26 | SX126x interrupt |
| LoRa RESET | 14 | Radio reset |
| LoRa BUSY | 25 | SX126x busy line |
| Battery ADC | 35 | Through a calibrated divider |
| Status LED | 2 | Board LED on common dev boards |

Keep GPS and LoRa antennas physically separated. The firmware reports RSSI/SNR once the radio driver is wired so bad installations can be spotted during field setup.

