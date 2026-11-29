# Octopus management protocol draft

Status: design only. No Octopus management protocol, authenticated companion
service, or Wi-Fi transport is implemented.

The Phase 2 `CFG` commands on the physical COM/UART port are a local
development interface for ordinary settings. They are not this protocol and
must not be bridged to a network or treated as authenticated commands.

## Scope

The protocol should carry device management messages independently of USB,
BLE, or Wi-Fi framing. It must not be confused with USB or BLE HID reports.
The first implementation should support read-only status and diagnostics.
Configuration and file updates come after authentication, storage
transactions, and physical-control tests.

## Logical envelope

Every request and response has:

| Field | Meaning |
| --- | --- |
| protocol_version | Major and minor version; unknown major versions fail closed. |
| message_id | Unique ID within a session for matching responses and rejecting duplicates. |
| message_type | Request, response, or event. |
| module_id | Registered module namespace, such as core or storage. |
| operation | Named operation within that namespace. |
| payload | Operation-specific bounded data with a documented schema. |
| session_id | Reference to an authenticated session, never a raw secret. |

Responses also contain a result code and, on failure, a short human-readable
reason. The logical schema is separate from its future wire encoding. A JSON
representation is useful for review; the embedded encoding, framing,
fragmentation, and maximum message size must be selected and tested before an
implementation is merged.

## Initial operation candidates

| Operation | Planned access | Physical action |
| --- | --- | --- |
| core.get_status | Read-only paired session | None |
| core.list_modules | Read-only paired session | None |
| storage.list_scripts | Authorized management session | None |
| storage.select_demo | Authorized management session | Required before later execution |
| core.cancel | Local button always works; remote cancellation may be allowed for an authenticated session | None |

These names are proposals, not commands accepted by current firmware. There
is no network-triggered HID execution operation in this draft. A future
execution request, if considered, must preserve the physical confirmation
boundary and be reviewed separately.

## Transport adapters and sessions

USB, BLE, and Wi-Fi adapters should parse their own frames, enforce transport
size limits, and pass complete logical messages to one dispatcher. Replies
must return through the same session; no module should inspect transport
internals. BLE fragmentation, USB endpoint choice, and Wi-Fi service
discovery are unresolved design decisions.

The authentication service must define provisioning, peer identity, permissions,
session expiration, replay protection, revocation, and key storage before any
state-changing operation is exposed. BLE HID pairing by itself is not a
management authorization decision. A disconnected session loses its pending
operations. No credential or secret may be logged or included in a status
response.

## Error and version behavior

Unknown modules, operations, versions, malformed frames, oversized payloads,
unauthorized requests, busy resources, invalid configuration, and storage
failures return distinct result codes. Parsing must be bounded before
allocation. A request that fails validation causes no partial configuration
change. Events are advisory; state-changing requests require a response and a
transaction identifier for retry handling.

## Implementation gate

Before shipping any adapter, add schema tests, malformed-frame tests,
reconnect and replay tests, transport parity tests, permission tests, and
on-device memory measurements. Keep the current button-only HID path working
throughout.
