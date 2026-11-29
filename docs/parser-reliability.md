# Parser reliability and memory

The current parser reads a complete plain-text file and stores its text plus
bounded actions in one `octopus_script_t`. It has no separate line buffer for
`STRING`; the only local fixed buffer is a 257-byte key-combination buffer.
The parser now finds LF inside the supplied byte count, strips one trailing CR,
then measures the line. `STRING`, `STRINGLN`, and `REM` remain in the bounded
8 KiB script buffer and may exceed 256 bytes. Other command lines stay capped
at 256 bytes to protect the small key-combination buffer on the task stack.
LF and CRLF use the same content-byte measurement.

## Memory and alternatives

On the host ABI used for tests, `octopus_script_t` is 10,264 bytes: an 8,193
byte text array, 128 actions of 16 bytes, and metadata. It is a static object
in `button_controller.c`, so it does not consume the execution task stack.
`script_storage.c` temporarily allocates at most 8,193 bytes to read the file;
all of its success and error paths free that buffer. The execution and button
tasks request 6,144 and 3,072 stack bytes respectively. Actual ESP32-S3 heap
and stack high-water marks have not been measured on hardware.

Bounded dynamic allocation for each line would add allocation failure and
cleanup paths without reducing the stored script or action array. Reading
lines directly from LittleFS could remove the temporary read buffer, but the
engine still needs the text for later keystrokes. A fully streaming engine
would require a larger change to validation and execution order, so the
bounded in-memory design remains appropriate for the 8 KiB script limit.

## Validation and cancellation

The uploader reads the script-size and line-size constants from
`firmware/components/module_hid/include/ducky_script.h` and applies the same LF/CRLF line measurement before
creating an image. The firmware parser remains authoritative for command
syntax, the 128-action cap, delays, and the 60-second estimated-runtime cap.
It validates the entire script before the engine sends keys.

The first debounced GPIO 4 press starts validation and execution. A second
press while validating or running requests cancellation. The engine checks
the request during each 10 ms delay slice and around keyboard reports; it
releases all pressed keys on exit. The controller also releases keys when the
task finishes. Cancellation cannot interrupt a transport callback while that
callback itself is blocking.

Affected files: `firmware/components/module_hid/ducky_script.c`, `firmware/components/module_hid/script_engine.c/.h`,
`firmware/components/hardware/button_controller.c`, `deploy-demo.ps1`, `tests/parser_test.c`, and
`tests/engine_cancel_test.c`. USB and BLE transport modules are unchanged.

## Verification

Host parser tests pass for LF and CRLF text lines at 255, 256, 257, and 357
content bytes, plus a long `STRINGLN` and long `REM`. They reject a 257-byte
key command with a line-numbered count and maximum. They also reject a text
line whose estimated typing time exceeds 60 seconds. The tests also
check the 128-action and 8,192-byte script limits. Host cancellation tests
confirm that cancellation stops harmless text entry and releases the mock
keyboard. Both test binaries passed AddressSanitizer and UndefinedBehaviorSanitizer.
PowerShell `-ValidateOnly` accepts the 357-byte text line and long `STRINGLN`
while rejecting a 257-byte key command; `-GenerateOnly` created and listed the
LittleFS image with both scripts. The current 429-byte `payload.txt` also
passed the host parser as six actions with a 27,210 ms estimated runtime.

An ESP-IDF firmware build and on-board stack high-water measurements remain
unverified because `idf.py` is unavailable in the current development shell.
