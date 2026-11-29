# Security policy

## Current support and trust boundaries

The main branch is the active development branch. There is no declared
production release or long-term support version. The current device accepts
plain-text local scripts in LittleFS, presents USB or BLE HID, and requires a
GPIO 4 button press before script execution. A second press requests
cancellation. The button and script bounds reduce accidental execution but
do not turn an untrusted script into a safe one.

There is no authenticated mobile or desktop control service, Wi-Fi management
listener, signed OTA update mechanism, or rollback partition in the current
firmware. BLE HID pairing must not be described as authorization for a future
management interface. The current COM flashing path, local configuration
console, and LittleFS script updates require physical access to the
development board. The configuration console has no authentication or
transport encryption and must not be exposed through a network serial bridge.
It can change ordinary preferences but cannot trigger HID execution; the
physical button remains required.

Use Octopus only on devices and networks you own or are authorized to test.
Do not place credentials, signing keys, captured traffic, personal data, or
target-specific scripts in the public repository.

## Report a vulnerability

Use GitHub's private vulnerability reporting option on the repository when
available. If it is unavailable, open a public issue requesting a private
contact channel without including exploit details, secrets, or affected
device identifiers. Include the firmware commit or release, board model,
reproduction with harmless data, expected and observed behavior, and
potential impact in the private report.

Maintainers should acknowledge a private report, reproduce it on an
authorized test setup, coordinate a fix and affected-version statement,
and publish a security advisory when appropriate. There is no promised
response-time SLA for this volunteer project.

## Security review gates for future work

Authentication, provisioning, revocation, replay defense, and permission
checks are prerequisites for a management protocol that changes state.
Signed images and rollback need a reviewed ESP-IDF OTA partition migration
and key-management plan. Secure Boot provisioning must be tested on spare
hardware because it changes recovery behavior. None of these controls
should be claimed as implemented until CI and hardware tests demonstrate
them.
