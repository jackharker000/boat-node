# Field Setup

1. Flash the current signed firmware image over USB at the dock.
2. Provision `node_id`, default slot, channel, and region (see below).
3. Confirm GPS lock with PPS present before enabling race mode.
4. Confirm the base beacon is received.
5. Check battery voltage and radio RSSI/SNR from telemetry.
6. Label the hardware unit with its `node_id`.

The boat-to-sail-number binding belongs in the admin/database layer, not in firmware. Swapping hardware between boats should not require reflashing.

## Provisioning (same binary on every boat)

Per-unit identity and calibration live in NVS, not in the compiled image, so one
build runs on all 50 boats. Configure each unit at the dock over the USB serial
console (115200 baud) — no custom build required:

```text
set node_id 12        # stable per-unit id (1..65534; 0 and 65535 reserved)
set slot 5            # default/registration slot (the beacon overrides during a race)
set region as923nz    # radio region
set freq 923.2        # channel centre frequency in MHz (923.0..925.0)
set vbat_cal 1980     # battery divider scale, milli-units (see Battery calibration)
show                  # print the current config — read it back to verify
save                  # persist to NVS
```

`show` is the operator's check against duplicate `node_id`s: a single unit
cannot see the rest of the fleet, so the firmware only refuses obviously invalid
ids (0, 65535) and leaves uniqueness to the operator reading `show` and the
labelled hardware. Values are validated before they are accepted; an invalid
argument is rejected and the previous value kept.

Note on **slot**: the provisioned slot is a default/registration value. During an
armed race the **base beacon's slot map is authoritative** — a node transmits
only on the slot the beacon assigns it, and stays silent if the beacon does not
assign it one (see `PACKET_FORMAT.md`).

## Battery calibration

`set vbat_cal <milli>` sets the divider scale: `battery_mv = adc_pin_mv *
milli/1000`. To calibrate a unit: measure the actual pack voltage with a meter,
read the firmware's reported `battery_mv` (serial diagnostics), and set
`vbat_cal = round(1000 * actual_mv / reported_pin_mv)`. Default `2000` assumes a
2:1 divider. Save afterwards.

