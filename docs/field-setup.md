# Field Setup

1. Flash the current signed firmware image over USB at the dock.
2. Provision `node_id`, initial slot, channel, and region settings.
3. Confirm GPS lock with PPS present before enabling race mode.
4. Confirm the base beacon is received.
5. Check battery voltage and radio RSSI/SNR from telemetry.
6. Label the hardware unit with its `node_id`.

The boat-to-sail-number binding belongs in the admin/database layer, not in firmware. Swapping hardware between boats should not require reflashing.

