# Contributing to Octopus

Octopus accepts changes that improve the current authorized laboratory
automation device and well-scoped proposals for future modules. Read
[the architecture](docs/ARCHITECTURE.md), [module guidelines](docs/MODULE_DEVELOPMENT.md),
[roadmap](ROADMAP.md), and [security policy](SECURITY.md) before proposing a
new capability.

## Start with a focused issue

Describe the target ESP32-S3 board, expected behavior, affected module,
resource needs, and a harmless reproduction. For new modules, state why an
existing ESP-IDF component or open-source library is insufficient. Keep
separate features in separate pull requests. A documentation proposal can
precede a firmware change where hardware or protocol behavior is uncertain.

## Local development

Use ESP-IDF v5.5.3 and target esp32s3. The project entry point is the
repository root; firmware source is under `firmware/`. The repository uses esp_tinyusb,
NimBLE/esp_hid, and LittleFS through the ESP-IDF component manager. Build
from an ESP-IDF terminal:

    idf.py set-target esp32s3
    idf.py build

The initial flash uses idf.py -p PORT flash. Later script edits use
deploy-demo.ps1 on Windows or `python tools/octopus.py scripts upload` on any
supported host and need no firmware rebuild. Settings use
`python tools/octopus.py config set`, also without a firmware build. See
[build instructions](docs/BUILD_AND_FLASH.md),
[configuration](docs/CONFIGURATION.md), and [storage](docs/STORAGE.md).
Use the board's COM
socket for flashing and its native USB socket for USB HID. Never run a
demonstration on a computer without authorization.

## Coding and interface rules

- Follow the surrounding C style and ESP-IDF error conventions. Keep source
  files small enough to review; give public functions a documented contract.
- Prefer a maintained ESP-IDF component over vendoring another stack.
  Identify the upstream version and license in NOTICE.md.
- Bound input, allocation, stack use, retry counts, and operation time.
  Validate complete scripts before emitting HID reports.
- Keep parsing and storage independent of USB and BLE report delivery.
  Release all pressed keys on completion, cancellation, disconnect, and error.
- Preserve GPIO confirmation for execution. A new remote management path
  must have authentication before it can change configuration or files.
- Keep secrets, private keys, captured data, and real-world target details
  out of source, tests, logs, and public issues.
- Use descriptive names, explicit error paths, and versioned persistent
  formats. Avoid introducing a second scripting syntax.

## Tests and review

Add host tests for portable parsing or protocol logic and device tests for
hardware behavior. Test valid boundaries, invalid input, cancellation, key
release, disconnect, and power cycle where relevant. Fixtures must contain
harmless text-entry or diagnostic data. Run the host tests and idf.py build
before requesting review; the Firmware workflow repeats these gates. State
which tests ran, the board used, and any test not possible in the pull request.
Do not describe a CI build as a hardware test.

Pull requests should explain the change, reason, files affected, dependency
or license impact, memory or flash impact, test results, and migration or
rollback steps. Changes to partitions, pairing, signing, or permissions need
an architecture and security review before firmware implementation.

## Releases

Until a release process is approved, GitHub Actions artifacts are development
builds. A release should have a tagged source revision, supported board list,
firmware and partition-layout version, checksums, license notices, test
results, known limitations, and recovery instructions. Signed OTA releases
remain future work; never commit signing keys.
