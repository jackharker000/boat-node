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

## Status LED & diagnostics

The status LED encodes the node state so a unit can be read at a glance:

| Pattern                  | Meaning                                   |
|--------------------------|-------------------------------------------|
| Fast blink (100/100 ms)  | Self-test fault (overrides all states)    |
| Even blink (500/500 ms)  | Booting / self-test                       |
| Brief blip (100/1900 ms) | Acquiring GPS fix + PPS                    |
| Quick blips (100/400 ms) | Have fix, waiting for a frame epoch (sync) |
| Near-solid (1900/100 ms) | Synced, transmitting in its slot (run)    |
| Off                      | Safe-shutdown (critical battery)          |

For detail, type `diag` on the serial console (a status line is also printed
every ~10 s):

```text
SRT v0.1.0-dev up=42s st=run fix=3D sats=9 hdop=1.2 age=120ms slot=7 \
  rssi=-97dBm snr=8.5 bat=3850mV beacon=1500ms fault=0x00
```

Fields: firmware version, uptime, state, fix type / satellites / HDOP / fix age,
assigned slot (`-` if unassigned), last RSSI/SNR, battery, time since the last
valid beacon (`never` if none), and the self-test fault bitmask.

## OTA firmware update (dock)

Firmware images are updated over **Wi-Fi at the dock** (or USB) — never over
LoRa. Config/slot changes go over the beacon (above), not OTA.

1. Type `ota` on the serial console to enter dock OTA mode. The unit brings up a
   soft-AP `srt-node-<node_id>` (password `kOtaApPassword`, change per fleet).
2. Push the new image with `pio run -e esp32dev -t upload --upload-port <AP-IP>`
   (or any ArduinoOTA client), authenticating with the AP password.
3. The image is written to the **inactive** OTA slot (app0/app1 A/B layout). On
   reboot it starts in a *pending* state; the firmware runs its power-on
   self-test and `OtaService::confirmBootOrRollback()` commits the image only if
   it booted healthy — otherwise the bootloader rolls back to the previous good
   image on the next reset.
4. **Image authenticity:** production builds must enable **Secure Boot V2** + a
   signed app image at the bootloader, so an unsigned/tampered image is rejected
   before it can run. The dock AP password gates *who* can push; secure boot
   gates *what* will run. (Rollback also requires a bootloader built with
   `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`.)

### Staged rollout

Never flash the whole fleet at once. Update **2–3 boats**, run them through a
full acquire → sync → transmit cycle (watch the serial diagnostics and confirm
the base receives their slots), and only then roll the image out to the rest. If
a staged unit fails to commit (rolls back, or self-test faults), stop and
investigate before proceeding.

## Battery calibration

`set vbat_cal <milli>` sets the divider scale: `battery_mv = adc_pin_mv *
milli/1000`. To calibrate a unit: measure the actual pack voltage with a meter,
read the firmware's reported `battery_mv` (serial diagnostics), and set
`vbat_cal = round(1000 * actual_mv / reported_pin_mv)`. Default `2000` assumes a
2:1 divider. Save afterwards.

