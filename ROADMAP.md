# Octopus roadmap

Status: phased migration plan, 2026-11-29. The Phase 2 repository structure
and local NVS settings interface are implemented in source; hardware validation
and power-loss testing are pending. Future modules are not part of the current
firmware.

## Phase 0 — protect the working HID baseline

Keep ESP-IDF 5.5.3, native USB HID, NimBLE HID, GPIO 4 confirmation and
cancellation, LittleFS scripts, and script-only upload. Record a board profile
for the currently tested two-socket ESP32-S3; the exact board model is still
unknown. Add repeatable USB and BLE checks for boot, pairing, reconnect,
script validation, one press to run, second press to cancel, and key release.

Exit criteria: CI firmware build and host tests pass; the board passes the
documented benign demonstrations after a power cycle. Record stack and heap
high-water values before adding more resident services.

## Phase 1 — define stable core interfaces

Introduce versioned status and module descriptors without changing HID
behavior. Startup orchestration has moved to `firmware/main/app_main.c` and
needs board validation. Add a static registry and
resource declarations for existing USB, BLE, button, and storage owners.
Create a board profile for the tested hardware. Do not add a generic HAL
wrapper around every ESP-IDF call.

Exit criteria: current demos behave identically; registry tests detect
duplicate IDs, dependency cycles, missing hardware, and resource conflicts.

## Phase 2 — storage and configuration

The source now defines versioned configuration records, NVS commit updates,
recovery to defaults for invalid records, and a catalog of local demonstration scripts.
Verify interrupted writes and restart persistence on hardware. Keep scripts in
their existing LittleFS partition and preserve the no-recompile workflow.
Separate script selection from execution and retain physical confirmation.

Exit criteria: interrupted writes leave the prior valid configuration
available on the tested board; script size, syntax, runtime, and authorization
checks agree between upload tooling and firmware.

## Phase 3 — transport-neutral management

Implement the read-only protocol draft in docs/PROTOCOL.md over one transport
first, then add authenticated BLE and USB management adapters. Evaluate Wi-Fi
management only after authentication and resource measurements. Pairing,
permission checks, session handling, and replay protection must precede
state-changing operations. A mobile or desktop companion may follow when a
stable protocol is tested.

Exit criteria: the same logical request has equivalent results across
implemented transports; malformed and unauthenticated traffic cannot change
device state; HID execution still requires the local button.

## Phase 4 — firmware release and recovery

Design a new partition table with OTA data and two app slots without losing
existing script storage. Add verified images, health checks, and rollback
using ESP-IDF facilities. Plan signing keys, private release builds, recovery
and key rotation before enabling signed updates or Secure Boot. This is a
partition and provisioning migration, not a routine script update.

Exit criteria: a failed or interrupted update returns to a working image;
release artifacts include checksums, dependency notices, a firmware version,
and board compatibility metadata. Hardware recovery is demonstrated.

## Phase 5 — optional diagnostics and ecosystem

Only after the core, authentication, and update gates: evaluate passive Wi-Fi
surveys, BLE discovery, signal visualization, network diagnostics, external
laboratory analysis tools, hardware expansion, companion apps, and a public
developer SDK. Each module needs a separate feasibility, authorization,
resource, privacy, and test review. No future wireless research module is
implemented by this roadmap.

## Sequencing risks

- The current partition table has one factory app; OTA requires migration.
- Wi-Fi and BLE share radio and memory resources; measure coexistence before
  promising simultaneous modes.
- The BLE HID example still contains upstream example structure; extracting
  it too early risks regression.
- Secure Boot provisioning can change device recovery options. Keep it out
  of the current hardware baseline.
