# Power Budget

This file is a measurement worksheet for the chosen hardware pack and update rate.

One TDMA frame is **4.85 s** (50 slots × 97 ms); this node transmits once per
frame inside its 97 ms slot. See `docs/tdma-timing.md`.

| Mode | Current | Duration | Cadence | Notes |
|---|---:|---:|---:|---|
| GPS active | TBD | Full race | Continuous | Prefer hot/warm GPS over repeated cold starts |
| MCU awake | TBD | TBD | Per slot | Wake just before the assigned slot (`PowerManager::sleepUntil`) |
| LoRa TX | TBD | ~57 ms nominal | Once per ~4.85 s frame | SF7/BW125; real 28-byte frame ~62 ms airtime |
| LoRa RX beacon | TBD | ~100 ms | Every ~2 s | Short downlink window to re-anchor epoch / arm |
| Sleep | TBD | Remainder of frame | Per frame | MCU/radio light-sleep between slots |

Acceptance target: one full race day with margin on the selected Li-ion/LiFePO4 pack. Below low-battery threshold, firmware may skip slots. Below critical threshold, firmware should fail silent rather than transmit unreliable data.

