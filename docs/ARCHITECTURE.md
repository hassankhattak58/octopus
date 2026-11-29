# Octopus architecture

Status: Phase 2 component and configuration implementation, 2026-11-29.
The registry, resource manager, authenticated protocol, Wi-Fi management,
and OTA remain proposals.

## Purpose and boundaries

Octopus is one ESP32-S3 firmware for authorized laboratory automation and
future wireless diagnostics. The current product is a button-controlled USB
or BLE HID keyboard with local scripts. Wi-Fi management, companion apps,
remote control, signed updates, and a module SDK are future work.

The current behavior is deliberately local: connecting USB or pairing BLE
does not execute a script. A GPIO 4 press starts validation and execution;
another press requests cancellation. The engine releases held keys on exit.
USB takes priority when both keyboard hosts are ready in `AUTO` mode.

## Repository layout

`firmware/main` owns startup and local COM configuration commands.
`firmware/components/{core,config,storage,hardware,module_hid,transport_usb,transport_ble}`
contain source and public `include/` directories. The repository-root
`CMakeLists.txt` remains the ESP-IDF project entry point to preserve existing
build commands. `config/` holds the JSON template and schema, `scripts/` the
active LittleFS source files, `scripts/examples/` demonstration references,
`tools/` development utilities, and `tests/` host tests. No empty OTA,
protocol, application, or SDK implementation directories were created.

| ESP-IDF component | Public interface | Internal dependencies and ownership |
| --- | --- | --- |
| `core` | `device_status.h` | ESP-IDF logging; process-wide status |
| `config` | `octopus_config.h` | cJSON and NVS; versioned preference record |
| `storage` | `script_storage.h` | LittleFS; scripts partition |
| `hardware` | `button_controller.h` | GPIO 4, FreeRTOS, HID engine and transports |
| `module_hid` | `ducky_script.h`, `script_engine.h`, `keyboard_transport.h` | Parser bounds, execution, cancellation, key release |
| `transport_usb` | `usb_hid.h` | esp_tinyusb and native USB HID |
| `transport_ble` | `ble_hid.h` | NimBLE, esp_hid and BLE HID gap |

## Component map

| Proposed responsibility | Current implementation | Migration decision |
| --- | --- | --- |
| Octopus Core | `firmware/main/app_main.c` initializes NVS, settings, USB, button, and BLE | Keep startup order covered by board checks; add a registry after module metadata is defined. |
| Hardware Abstraction Layer | ESP-IDF GPIO, TinyUSB, NimBLE and esp_hid calls in existing files | Keep these drivers. Introduce a board profile only after another board is tested. |
| Module Registry | None | Add a small static registry in a later phase; no dynamic code loading. |
| Resource Manager | Implicit ownership of GPIO 4, USB peripheral, BLE radio, LittleFS | Add explicit resource declarations before adding Wi-Fi or hardware modules. |
| Device Status Manager | firmware/components/core/device_status.c logs idle, validating, running, error | Reuse; later expose a versioned status snapshot. |
| Unified Communication Protocol | None | Define logical messages first; transport adapters come later. |
| USB Transport | firmware/components/transport_usb/usb_hid.c uses esp_tinyusb | Keep the working HID implementation. A future control endpoint must not silently change its HID behavior. |
| BLE Transport | firmware/components/transport_ble/ble_hid_device.c and esp_hid_gap.c use NimBLE/esp_hid | Keep the working HID service. A future control GATT service needs separate authentication. |
| Wi-Fi Transport | None | Add only after resource and coexistence measurements. |
| Authentication and Pairing | BLE HID pairing provided by the current stack; no management identity | Do not treat HID pairing as authorization for a future control service. Design provisioning and revocation before remote configuration. |
| Configuration Manager | `firmware/components/config` validates versioned JSON and commits one NVS record | Reuse for ordinary preferences; local COM console is not a remote management protocol. |
| File Storage | firmware/components/storage/script_storage.c mounts LittleFS scripts partition | Reuse for scripts; device-originated files need file-level updates later. |
| Firmware Update Manager | COM flashing and CI artifact; one factory app partition | Plan OTA slots, signed image verification, health checks, and rollback. Do not alter the current partition table in this phase. |

The parser in firmware/components/module_hid/ducky_script.c is portable C. The engine in
firmware/components/module_hid/script_engine.c consumes validated actions through the common
firmware/components/module_hid/include/keyboard_transport.h interface. firmware/components/hardware/button_controller.c owns physical
execution and cancellation. These boundaries are the stable starting point.

## Current data flow

    GPIO 4 press
        -> button controller
        -> LittleFS script load and complete validation
        -> bounded execution engine
        -> selected USB or BLE keyboard transport
        -> neutral keyboard report on completion, failure, or cancellation

The scripts partition is separate from the app image. deploy-demo.ps1 can
replace that partition without recompiling firmware. It is not an authenticated
device-management protocol. Settings are a separate NVS record updated over
the local COM console. A firmware update still requires an app build and
flash today. See [configuration](CONFIGURATION.md) and [storage](STORAGE.md).

## Proposed module contract

A module descriptor should declare a stable ID, API version, capabilities,
dependencies, required resources, configuration schema version, supported
board profiles, and a lifecycle: probe, initialize, start, stop, and report
status. The registry should reject duplicate IDs, missing dependencies,
dependency cycles, resource conflicts, and unsupported hardware before
starting a module. Modules must release resources and report failures without
blocking unrelated modules. The initial registry can be a compile-time table;
runtime loading is outside the scope of ESP32-S3 firmware.

The resource manager should account for GPIO pins, USB roles and endpoints,
BLE services and connection slots, Wi-Fi/BLE radio coexistence, FreeRTOS task
stack and priority, heap, NVS namespaces, LittleFS paths, and flash partitions.
Capacity values must come from measurements on the actual board. A module
request must be checked before initialization and released on stop or failure.

The HAL should expose only board differences required by a second supported
board: button pin and polarity, status LED, native USB wiring, flash size, and
optional display or battery. Existing ESP-IDF drivers remain the lower layer.

## Future control plane

docs/PROTOCOL.md defines a transport-neutral logical envelope. Future USB,
BLE, and Wi-Fi adapters will translate framing into the same dispatcher.
Authentication binds a peer identity and permissions to a session; transport
connectivity alone grants no management permission. Script updates require
validation, explicit target selection, and an atomic storage operation.
Sensitive execution still needs a local physical action. No control-plane
listener or remote execution endpoint exists now.

## Update and storage migration

The current firmware/partitions.csv has one factory app (0x10000, 0x170000) and a
LittleFS scripts partition (0x180000, 0x80000). OTA rollback needs an OTA data
partition and at least two app slots, so it requires a reviewed layout and
migration procedure. Signed update verification and optional Secure Boot v2
need a separate key-management plan; signing keys must never enter this
repository. Secure Boot changes eFuses and can affect recovery, so it must
follow hardware-specific testing and a documented recovery path.

ESP-IDF references: [OTA and rollback](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/system/ota.html),
[Secure Boot v2](https://docs.espressif.com/projects/esp-idf/en/v5.5.3/esp32s3/security/secure-boot-v2.html),
and [Wi-Fi/BLE coexistence](https://docs.espressif.com/projects/esp-idf/en/release-v5.5/esp32s3/api-guides/coexist.html).

## What stays unchanged during this review

The ESP-IDF framework, TinyUSB and NimBLE HID paths, GPIO 4 trigger,
LittleFS script partition, script-only upload utility, and current parser
limits remain as they are. This document does not add new radio features or
change firmware behavior.
