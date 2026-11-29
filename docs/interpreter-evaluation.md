# DuckyScript interpreter evaluation

## Existing Octopus layout

Octopus uses ESP-IDF 5.5.3, Espressif TinyUSB, NimBLE HID, GPIO 4, and a
LittleFS `scripts` partition at `0x180000` (512 KiB). The current interpreter
is `firmware/components/module_hid/ducky_script.c`; the execution engine, USB and BLE transports, storage,
and button controller are separate modules. USB selects `notepad.txt`; BLE
selects `hello.txt`. A debounced button press starts execution; another press
while it is running requests cancellation.

## Compared implementations

| Project | Source and license | Fit | Limitations |
| --- | --- | --- | --- |
| [s3-ducky](https://github.com/kanishka-sahoo/s3-ducky) | Portable `components/ducky` C component; Apache-2.0 | ESP-IDF component exposes HID report and timing callbacks, so Octopus could retain its current framework and transports. Includes host tests and line-numbered errors. | Project describes itself as pre-release; repository had only one commit when reviewed. It is not complete DuckyScript 3.0. No cancellation callback. Keyboard callback needs six-key reports, while Octopus's current transport handles one key. Memory use on Octopus has not been measured. |
| [DuckyESP](https://github.com/CapibaraZero/DuckyESP) | Flex/Bison parser, GPL-3.0 | Broad DuckyScript-inspired syntax. | Arduino framework and other library dependencies; migration and GPL obligations. Its own support table excludes several control-flow features despite broad README claims. |
| [esp-ducky](https://github.com/ytaa/esp-ducky) | C++ parser inside ESP-IDF firmware; MIT | Same framework family. | Parser is coupled to its USB device and Wi-Fi application. README lists a smaller command subset; no BLE adapter. |
| [Hak5 payload collection](https://github.com/hak5/usbrubberducky-payloads) | Example scripts | Useful syntax examples. | Contains payloads, not an interpreter or reusable firmware library. |

These repositories and their source, documentation, and license files were
reviewed on 2026-11-28. The most practical technical candidate is the
`s3-ducky` component, but its short history means it cannot yet be described
as an established or proven maintained dependency. Pinning a reviewed commit
and retaining its Apache-2.0 notice would be necessary for reproducibility.

## Compatibility boundaries

Hak5 DuckyScript 1.0 centers on linear keyboard input, comments, and delays.
DuckyScript 2.0 was used on the Key Croc and includes device-specific behavior.
DuckyScript 3.0 adds structured control flow, functions, variables, and device
features. Compatibility is implementation-specific, not guaranteed by the
language name. The candidate's [syntax reference](https://github.com/kanishka-sahoo/s3-ducky/blob/main/docs/DUCKYSCRIPT.md)
lists its actual accepted commands. It explicitly excludes mixed attack modes,
storage or exfiltration commands, non-US layouts, and other vendor features.

## Integration checks before adopting the component

1. Retain ESP-IDF and the current LittleFS partition.
2. Confirm both USB and BLE HID descriptors can send six non-modifier keys and
   modifiers, or document a reduced compatible subset.
3. Resolve cancellation in the interpreter and long delays without breaking
   key release. The current API does not expose a cancellation callback.
4. Bound script bytes, line count, execution steps, time, and heap use.
5. Verify parse failures and final neutral HID reports on both transports.
6. Preserve the Apache-2.0 license and any dependency notices.

No component was integrated, built, flashed, or tested as part of this
evaluation.
