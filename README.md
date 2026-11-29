# Octopus

Octopus is an open-source ESP32-S3 platform for authorized laboratory automation and future wireless diagnostics. The current firmware runs bounded text-entry scripts over native USB HID or BLE HID after physical button confirmation. It uses ESP-IDF v5.5.3. Connecting USB or pairing BLE never starts a script. Firmware is organized into ESP-IDF components under [firmware](firmware); active preferences are a versioned NVS record updated separately from firmware.

| Available now | Planned, not implemented |
| --- | --- |
| USB and BLE HID keyboard, GPIO 4 run/cancel control, LittleFS script storage, script-only upload, local COM configuration updates, CI firmware build | Module registry, resource manager, board HAL, authenticated management protocol, Wi-Fi management, companion apps, signed OTA updates and rollback |

Start with the [architecture](docs/ARCHITECTURE.md), [phased roadmap](ROADMAP.md), [module guidelines](docs/MODULE_DEVELOPMENT.md), [configuration](docs/CONFIGURATION.md), [storage](docs/STORAGE.md), [build guide](docs/BUILD_AND_FLASH.md), and [protocol draft](docs/PROTOCOL.md). Contributors should read [CONTRIBUTING.md](CONTRIBUTING.md) and [SECURITY.md](SECURITY.md). The protocol and registry are design proposals; the component and configuration changes are implemented.

## Current hardware and use

The tested board has separate COM and native USB sockets; its exact product
model has not been recorded. Other ESP32-S3 boards need a pinout and HID
compatibility check before being listed as supported.

Use an ESP32-S3 board with native USB and a button from **GPIO 4 to GND** (internal pull-up enabled). The pin can be changed in `idf.py menuconfig`. On the two-socket board, **COM** is for flashing and serial logs; **USB** is the HID keyboard connection. The BLE pairing name is **Octopus Kbd**. Test only on a computer you own or may use.

Install [ESP-IDF v5.5.3](https://docs.espressif.com/projects/esp-idf/en/v5.5.3/esp32s3/get-started/index.html), then in its terminal, from the repository root, run:

```powershell
idf.py set-target esp32s3
idf.py build
idf.py -p COM3 flash monitor
```

Replace `COM3` with your serial port. This is the initial firmware installation or the path for firmware changes. The build creates a LittleFS image from [scripts](scripts); `flash` installs both the app and scripts. The [Firmware workflow](.github/workflows/firmware.yml) runs parser tests and builds `octopus-merged.bin`. Flash that artifact at offset zero with `python -m esptool --chip esp32s3 --port COM3 write-flash 0x0 octopus-merged.bin`.

Serial output lists available `.txt` files. **Click the GPIO 4 button once** to validate and run the script; **click again while it is validating or running to cancel**. USB takes priority when ready and runs `notepad.txt`; otherwise a paired BLE host runs `hello.txt`. No host means no run. Only one script runs at a time. The engine releases keys when it finishes, fails, or is cancelled. Connecting USB or pairing BLE alone does not run a script. The current USB example types harmless text.

### Update scripts

Install the script uploader dependencies once:

```powershell
python -m pip install -r requirements-script-upload.txt
```

After the firmware is installed, edit [payload.txt](payload.txt) and connect the board's **COM** socket. Run:

```powershell
.\deploy-demo.ps1 -Port COM3
```

This copies `payload.txt` to `scripts/notepad.txt`, creates a local LittleFS image from root-level `.txt` files in `scripts`, and writes **only** the 512 KiB `scripts` partition at `0x180000`. It does not rebuild firmware, commit, push, or use GitHub Actions. The BLE script `scripts/hello.txt` is included in the same partition image. To update BLE instead, run `.\deploy-demo.ps1 -Port COM3 -Transport BLE`; the root payload is copied to `hello.txt`. Use `-ScriptFile path\to\your.txt` to choose another source file. `-ValidateOnly` checks script size, NUL bytes, and normalized command-line lengths without changing files; `-GenerateOnly` creates and lists the image without connecting a board. The firmware validates commands, action count, and estimated runtime on button press. This public repository must not contain secrets. The uploader expects the board to have the partition layout in [firmware/partitions.csv](firmware/partitions.csv).

### Update ordinary settings

Edit [config/settings.json](config/settings.json), install `requirements-script-upload.txt`, and connect the board's COM socket. Settings are stored in NVS and update without an app build or LittleFS rewrite:

```powershell
python tools/octopus.py config validate --file config/settings.json
python tools/octopus.py config backup --port COM3 --file settings.local.json
python tools/octopus.py config set --port COM3 --file config/settings.json
python tools/octopus.py config get --port COM3
```

The config console requires the Phase 2 firmware to be flashed once. See [configuration details](docs/CONFIGURATION.md) for defaults, ranges, settings that need a restart, and factory reset. The local COM console is a development interface; authenticated remote management remains future work.

Boards running firmware from before long `STRING` support need **one firmware update** using the initial installation commands above. Subsequent text changes use the script-only uploader.

## Supported DuckyScript-style commands

| Syntax | Action |
|---|---|
| `REM text` | Comment |
| `STRING text`, `STRINGLN text` | Type text; `STRINGLN` adds Enter |
| `DELAY ms` | Pause 0–10000 ms |
| `DEFAULT_DELAY ms`, `DEFAULTDELAY ms` | Pause after later text/key actions |
| `ENTER`, `RETURN`, `TAB`, `SPACE`, `BACKSPACE`, `ESC`, `ESCAPE`, `DELETE` | Single key |
| `UP`, `DOWN`, `LEFT`, `RIGHT` (optionally `ARROW` suffix) | Arrow key |
| `HOME`, `END`, `F1`–`F9` | Single key |
| `CTRL`, `CONTROL`, `SHIFT`, `ALT`, `GUI`, `WIN`, `WINDOWS` plus one key | Combination, e.g. `GUI r`, `CTRL ALT DELETE` |

Commands are case-insensitive. Text retains its case; leading separators after STRING are ignored. Text uses a US keyboard layout and printable US ASCII; unsupported characters and commands fail validation with a line number. Limits: 8192 bytes per file, 256 content bytes for key/delay command lines, 128 actions, 10000 ms per delay, and 60 seconds estimated runtime. `STRING`, `STRINGLN`, and `REM` lines may exceed 256 bytes, subject to the file-size and runtime limits. LF and CRLF behave identically. This is a **subset**, not complete Hak5 DuckyScript 3. Variables, loops, conditionals, `ATTACKMODE`, non-US layouts, and host-side features are unsupported. The board has no display; selection and errors appear in serial logs. See [parser reliability notes](docs/parser-reliability.md) for memory and validation details.

## Architecture and library choice

The [architecture review](docs/ARCHITECTURE.md) maps the current source files
to proposed core services. The [interpreter evaluation](docs/interpreter-evaluation.md)
records library fit and compatibility limits. Future interfaces in those
documents are design proposals, not firmware features.

`ducky_script` parses and validates without ESP-IDF dependencies. `script_storage` mounts LittleFS and lists files. `script_engine` executes through `keyboard_transport`, implemented by the existing USB and BLE paths. `button_controller` owns the physical control; `device_status` reports state. A future mobile app can select a file through a separately authenticated control service while retaining local confirmation.

| Option | ESP32-S3 transport / language | Memory and dependencies | License, maintenance, and fit |
|---|---|---|---|
| [Espressif esp_tinyusb](https://components.espressif.com/components/espressif/esp_tinyusb) + [esp_hid/NimBLE](https://github.com/espressif/esp-idf/tree/v5.5.3/examples/bluetooth/esp_hid_device) | Native USB + BLE; no script parser | Already present; NimBLE is the lighter BLE host | Espressif maintained; selected to preserve working paths |
| [Arduino ESP32 USB HID](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/usb.html) | Native USB; no parser | Adds Arduino core | Maintained, but requires framework migration |
| [Adafruit TinyUSB Arduino](https://github.com/adafruit/Adafruit_TinyUSB_Arduino) | Native USB; no parser | Adds Arduino and Adafruit wrapper | Active, redundant with current TinyUSB |
| [T-vK ESP32-BLE-Keyboard](https://github.com/T-vK/ESP32-BLE-Keyboard) | BLE only; no parser | Arduino BLE/NimBLE | Open source, but would replace working IDF BLE path |
| [s3-ducky](https://github.com/kanishka-sahoo/s3-ducky) | USB firmware with a portable C interpreter component | ESP-IDF component; no BLE adapter in that project | Apache-2.0; potential future interpreter evaluation, with cancellation and HID report compatibility work |

The comparison is qualitative; no cross-library RAM or flash benchmark was run. [Hak5’s payload repository](https://github.com/hak5/usbrubberducky-payloads) is a payload collection, not a drop-in ESP32-S3 interpreter. [joltwallet/littlefs](https://components.espressif.com/components/joltwallet/littlefs) provides script storage. See [NOTICE.md](NOTICE.md) for licenses and attribution. Parser tests run in CI before the ESP-IDF build; hardware behavior after these changes requires verification on the board.
