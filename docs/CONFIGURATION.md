# Configuration

Octopus stores active ordinary preferences as one versioned JSON record in the
`octopus_cfg` NVS namespace. The repository's
[`config/settings.json`](../config/settings.json) is a template, not a file
automatically executed by the device. Its
[`settings.schema.json`](../config/settings.schema.json) describes the fields
for tools and future companion interfaces. The firmware validates the same
known types, values, and ranges before committing a record. Missing optional
fields use built-in defaults; `schema_version` must be `1`.

The local CLI validates and compacts a file before sending it over the board's
COM/UART connection. The firmware validates again, writes a single NVS key,
and makes the new record active only after `nvs_commit` succeeds. An invalid
stored record causes built-in defaults to load at boot. A write failure leaves
the previous active record in memory. NVS retains the previous valid value
across interrupted writes by design; verify this on the target board before
claiming power-loss recovery as tested.

Install `python -m pip install -r requirements-script-upload.txt`, then use:

```text
python tools/octopus.py config validate --file config/settings.json
python tools/octopus.py config backup --port COM3 --file settings.local.json
python tools/octopus.py config set --port COM3 --file config/settings.json
python tools/octopus.py config get --port COM3
python tools/octopus.py config defaults --port COM3
```

`backup` writes a host-side copy atomically. `set` accepts that file to
restore it. Keep backups private if they later contain personal preferences.
The local COM console is a development interface requiring physical UART
access; it is not an authenticated remote management service. Do not expose
the COM port through a network serial bridge.

| Setting | Current effect | When applied |
| --- | --- | --- |
| `device.log_level` | ESP-IDF log level | Immediately |
| `device.default_mode` | `AUTO` prefers USB, `USB`/`BLE` selects only that ready HID transport | Next button press |
| `keyboard.layout` | `US` only; other layouts rejected | Validation |
| `keyboard.typing_interval_ms` | HID key press and release wait, 10–1000 ms | Next key |
| `keyboard.demonstration_delay_ms` | Pause before a validated demonstration, 0–5000 ms | Next button press; cancel remains available |
| `button.debounce_ms` | Physical button debounce, 10–250 ms | Next press |
| `usb.product_name` | USB product descriptor | Restart and re-enumeration |
| `bluetooth.device_name` | BLE advertised name | Restart and re-pair if needed |
| `modules.hid_enabled` | Allows or blocks new button-triggered HID runs | Next press |
| `device.name`, `led.*`, `wifi.enabled`, `storage.auto_backup` | Stored and validated for future hardware/services; no current runtime effect | Future implementation |

The fixed script size, action count, runtime, and physical confirmation are
not editable settings. The engine also enforces its 60-second wait budget when
typing intervals change; reaching it stops execution and releases keys. The
firmware accepts settings up to 1536 compact JSON bytes. General names are
1–32 printable ASCII characters; the BLE name is limited to 20. Quotes and
backslashes are rejected. Unknown fields are rejected; a future schema
version must define their behavior. A version other than 1 is rejected. No
migration to another schema version exists yet.

The local configuration console has an 8 KiB FreeRTOS task stack and accepts
at most 1536 JSON bytes. Validation uses a temporary cJSON tree and a small
settings struct; it does not keep the JSON document on heap after validation.
Measure heap and stack high-water marks on the actual ESP32-S3 before adding
more resident services.
