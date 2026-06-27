# Power Budget

This file is a measurement worksheet for the chosen hardware pack and update rate.

| Mode | Current | Duration | Cadence | Notes |
|---|---:|---:|---:|---|
| GPS active | TBD | Full race | Continuous | Prefer hot/warm GPS over repeated cold starts |
| MCU awake | TBD | TBD | Per slot | Wake before assigned slot |
| LoRa TX | TBD | ~57 ms | Per frame | SF7/BW125, 20-byte payload target |
| LoRa RX beacon | TBD | TBD | Periodic | Short downlink window |
| Sleep | TBD | Remainder | Per frame | MCU/radio sleep state |

Acceptance target: one full race day with margin on the selected Li-ion/LiFePO4 pack. Below low-battery threshold, firmware may skip slots. Below critical threshold, firmware should fail silent rather than transmit unreliable data.

