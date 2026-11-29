# Module development guidelines

Status: design guidance. ESP-IDF source is separated into components, but a
module registry and public SDK do not yet exist. The USB/BLE HID path is the
reference behavior to preserve.

## Proposed descriptor

Each future module should declare:

| Field | Purpose |
| --- | --- |
| module_id and API version | Stable namespace and compatibility contract. |
| capabilities | Operations and events the module provides. |
| dependencies | Other modules and ESP-IDF components required to start. |
| resources | GPIO, USB role/endpoints, BLE services, Wi-Fi radio time, tasks, heap, flash, NVS, or filesystem paths. |
| configuration version | Schema and migration rules for persisted settings. |
| hardware support | Explicit board profiles and optional peripherals. |
| lifecycle | Probe, initialize, start, stop, and status/error reporting. |

Descriptors should be static in firmware. The future registry should reject
cycles, duplicate IDs, missing resources, and unsupported boards before a
module starts. A failed start must release acquired resources. No dynamic
module loading is planned.

## Boundaries

Each existing component has a `CMakeLists.txt` with explicit dependencies,
public headers under `include/`, and private C files in its component root.
Use `REQUIRES` only for interfaces exposed by public headers and
`PRIV_REQUIRES` for internal dependencies. Add a short component README when
a new component introduces behavior beyond the root architecture docs.

A module should communicate through core interfaces, not call another
module's private driver or assume a particular control transport. Transport
adapters carry protocol frames; they do not decide module permissions.
Hardware differences belong in board profiles only after a second board is
tested. Keep configuration and script data in versioned storage, separate
from firmware source.

For the existing HID capability, firmware/components/module_hid/ducky_script.c validates text,
firmware/components/module_hid/script_engine.c executes bounded actions, firmware/components/module_hid/include/keyboard_transport.h
defines report delivery, firmware/components/transport_usb/usb_hid.c and firmware/components/transport_ble/ble_hid_device.c send
reports, and firmware/components/hardware/button_controller.c owns physical confirmation. New
modules must not bypass this controller or leave pressed keys active.

## Contribution checklist

1. State the user-visible purpose, supported hardware, dependencies, and
   license of reused code.
2. Declare estimated flash, heap, stack, radio, pin, and partition needs;
   measure actual use on the target board before release.
3. Define configuration schema, error states, cancellation, and cleanup.
4. Add host tests for portable logic and board tests for peripherals,
   reconnects, power loss, and resource conflicts.
5. Document protocol operations only after their authentication and framing
   contracts are reviewed.
6. Update README, ROADMAP, architecture, NOTICE, and security guidance when
   the module changes public behavior or dependencies.

Start with a small passive module such as status reporting when the registry
exists. Wi-Fi and BLE surveys, external analysis tools, and expansion
hardware remain roadmap proposals and need separate feasibility reviews.
