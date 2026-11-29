# Build, flash, and development commands

Use ESP-IDF v5.5.3 with target `esp32s3`. The project entry point remains the
repository root; firmware sources and partitions are under `firmware/`.
Install the [ESP-IDF toolchain](https://docs.espressif.com/projects/esp-idf/en/v5.5.3/esp32s3/get-started/index.html)
before building.

```text
python tools/octopus.py firmware build
python tools/octopus.py firmware flash --port COM3
```

Equivalent ESP-IDF commands from the root are `idf.py set-target esp32s3`,
`idf.py build`, and `idf.py -p COM3 flash monitor`. Flash through the board's
COM socket. Native USB is the keyboard connection. The root
`deploy-demo.ps1` remains a compatibility wrapper for existing Windows
script-only uploads.

Install script and serial utilities with
`python -m pip install -r requirements-script-upload.txt`:

```text
python tools/octopus.py scripts validate --file scripts/examples/hello.txt
python tools/octopus.py scripts upload --file payload.txt --transport USB --port COM3
python tools/octopus.py config validate --file config/settings.json
python tools/octopus.py config set --file config/settings.json --port COM3
python tools/octopus.py device info --port COM3
python tools/octopus.py device logs --port COM3
```

`scripts upload --generate-only` creates an image without touching hardware.
The script upload changes only the LittleFS partition. A settings update
changes only the NVS record and requires firmware with the Phase 2 config
console installed once. The uploader does not compile an app. Script syntax
is still fully checked by the firmware before button-triggered execution.
The host utility checks file size and line boundaries first.

The [Firmware workflow](../.github/workflows/firmware.yml) runs Python tests,
portable C parser/cancellation tests, and an ESP-IDF build. Hardware checks
must be run separately on the two-socket board; a CI build does not prove
USB enumeration, BLE pairing, NVS power-loss recovery, or button behavior.

## Board acceptance checks after flashing

1. With only COM connected, run `device info` and `config get`; confirm a
   valid version 1 response.
2. Change `button.debounce_ms` to a harmless value such as 50, apply with
   `config set`, restart, and confirm `config get` retains it.
3. Connect native USB to an authorized lab computer. Press GPIO 4 once and
   confirm the harmless Notepad demonstration. Press again during a long
   demonstration and confirm cancellation and key release.
4. Pair a BLE host with native USB disconnected. Confirm one press runs the
   harmless BLE text demonstration and a second press cancels it.
5. Back up settings, restore defaults, and restore the backup. Repeat after
   a power cycle. Test interrupted NVS writes only on a recoverable board.

These checks have to be recorded with the actual board model and firmware
commit. They have not been substituted by host tests.
