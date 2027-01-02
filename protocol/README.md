# LightHub Protocol 1.1 — accepted wire extensions

The canonical C++ wire definitions live in
`esphome/components/lighthub/lighthub_protocol.h` so the ESPHome component is
self-contained when copied into an ESPHome build tree. `lighthub_protocol.h`
in this directory is the firmware/test include path. Revision 1.1 keeps the
existing 29-bit CAN identifier and the 8-byte `itemCommand` layout
byte-for-byte compatible with protocol 1.0.

## Changes from protocol 1.0

| Payload type | Value | Purpose |
|---|---:|---|
| `itemQuery` | 9 | Status request using a normal CAN data frame. Replaces the unimplemented RTR-based request. |
| `capabilities` | 10 | Protocol version and feature flags, request/response. |

Payload types 11–15 remain free. `configFrame` (3) is unchanged in this
revision; streaming and configuration transfer are not part of the first
ESPHome/ESP-NOW implementation.

## CAN identifier

Unchanged 29-bit extended identifier:

- bits 0..5 — `subItemId` (63 = no subitem, bit 5 = command subitem flag);
- bits 6..15 — `itemId`; bits 0..15 together are `subjId`;
- bits 16..23 — `deviceId`;
- bits 24..27 — `payloadType`;
- bit 28 — `status` (0 request/command, 1 response/status);
- bits 29..31 — reserved, must be zero.

`subjId` is interpreted per payload type: item address for `itemCommand` and
`itemQuery`, full 16-bit CRC/sequence for lookup/config frames.

## `itemQuery`

A normal CAN data frame, no RTR:

| Field | Value |
|---|---|
| `status` | 0 |
| `payloadType` | 9 |
| `deviceId` | target device ID; zero/broadcast is rejected |
| `itemId`, `subItemId` | requested item/subitem |
| DLC | exactly 1 |
| byte 0 | requested suffix (`S_*`) or 0 for the default status |

The response is an ordinary `itemCommand` status report (`status=1`,
`deviceId` = reporting controller ID, DLC=8). The current LightHub responder
reads the stored root item (`itemId` 1..1023, `subItemId=63`): suffix 0 returns
the snapshot, `cmd` requires a stored command and `set` a stored parameter.
It does not run the driver or make a new measurement. Unknown or empty items,
subitems, unsupported suffixes (including `val`), wrong destinations and
malformed requests are ignored. Driver-specific statuses can still be received
as unsolicited `itemCommand` frames.

## `capabilities`

Request (`status=0`): targeted as above, `subjId=0`, DLC=1, byte 0 = 0.

Response (`status=1`, `deviceId` = reporting controller ID, `subjId=0`, DLC=8):

| Byte | Content |
|---:|---|
| 0 | protocol major (1) |
| 1 | protocol minor (1) |
| 2–5 | capability flags, uint32 little-endian |
| 6–7 | reserved, must be zero |

Capability bits: `0x01` itemQuery, `0x02` uptime heartbeat, `0x04` lookup
client, `0x08` lookup server, `0x10` config client, `0x20` config server,
`0x40` OTA entry from the application, `0x100` OTA bootloader.
Capabilities describe implemented features, not authorization.

## Explicit payload layout

The legacy `itemCommand` payload is fixed as 8 bytes:

| Byte | Content |
|---:|---|
| 0 | `cmdCode` |
| 1 low nibble | `itemArgType` (`ST_*`) |
| 1 high nibble | `cmdEffect` (reserved) |
| 2 | `suffixCode` |
| 3 | `cmdParam` (reserved) |
| 4–7 | raw parameter bits, uint32 little-endian |

Floats use IEEE-754 binary32 bit patterns. `ST_STRING` pointers are not
portable across devices and are not serialized. `ST_TENS` scale is 100.

## Compatibility and constraints

- The legacy six-byte `lookupMAC` request and reply remain supported. The
  optional request extension below needs no change to the reply. Commands,
  statuses and legacy config streaming retain their wire formats.
- New firmware advertises the flags it implements; old firmware ignores the
  two new payload types.
- A capabilities request is not broadcast and grants no permissions.
- RTR frames are dropped on receive where the platform exposes the flag, and
  `processPacket(..., rtr=true)` rejects them explicitly.
- This revision does not implement config transfer over radio.

## Optional lookupMAC request extension

Extended CAN data ID `0x02000000`, DLC 6 or 8. Bytes 0–5 are the MAC. For
DLC 8, byte 6 is the hardware target (0 = unspecified); byte 7 is `0x10`
plus mode (0 app, 1 boot, 2 recovery) and bit 2 if CAN OTA is supported.
Unrecognized version, reserved bit 3 or mode 3: use the MAC only. Current
`stm32-noip` sends `01 10` after the MAC. LightSpot OTA application, boot
and recovery send `01 14`, `01 15` and `01 16` respectively. An ESPHome node
with `discovery_mac` sends `02 10` and checks the reply against its configured
`controller_id`. The reply retains DLC 6, the
same MAC, `status=1`, nonzero assigned ID and configuration CRC16 in `subjId`.
The extension does not change the capabilities version. Node OTA support
and the master's HTTP `can_ota:1` are independent. See [the Studio event contract](can_studio_v1.md).

## Host checks

```sh
clang++ -std=c++11 -Wall -Wextra -Werror protocol/tests/test_protocol.cpp -o /tmp/lh_protocol_test
/tmp/lh_protocol_test
python3 protocol/tests/test_protocol.py
```

Vectors in `vectors.json` are synthetic contract checks, not CAN captures.

## Implementation status

Stage 0 source locks used locally: LightHub `49ed6edfc0d85e0d8e26a4d22eb3dd37c6d335ff`,
ESPHome `95e8e79b832f97cf3843e61dffa91364f1a465a0` (`2026.12.2`).

- Firmware CAN driver handles `itemQuery` and `capabilities` requests, ignores
  RTR, and advertises protocol 1.1 capabilities (`lighthub/candriver.*`).
- The [ESPHome component](../esphome/components/lighthub/README.md) implements
  CAN commands, status reports, typed local items, discovery and remote panels.
  Its experimental ESP-NOW transport does not stream configuration or firmware.
- LightHub masters handle [signed LightSpot application updates](../documentation/integrations/can_ota.md)
  over CAN using `OTAFrame` (4) and `auth` (5). This is separate from ESPHome OTA.
