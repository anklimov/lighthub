# LightHub external component for ESPHome

Target: **ESPHome 2026.12.2**. Wire contract: **LightHub protocol 1.1**
(`lighthub_protocol.h`, also used by LightHub firmware through
`protocol/lighthub_protocol.h`).

[Home Assistant bench instructions (Russian)](../../README.md) ·
[Ready-to-copy Device Builder YAML](../../lighthub-can.yaml)

## Implemented scope

CAN-only command/status gateway and native ESPHome entities:

- receives legacy 8-byte `itemCommand` status reports (status=1) and delivers
  them to explicitly mapped entities;
- sends legacy `itemCommand` commands to one explicit non-zero target;
- sends `itemQuery` only after a remote controller returned capabilities with
  `CAP_ITEM_QUERY`; no RTR fallback and no invented status query;
- handles `capabilities` requests directed to the local controller ID and
  caches remote capability responses in a bounded table;
- sends `UpTime` heartbeat metric when a local `controller_id` is configured;
- rejects RTR, standard IDs, reserved identifier bits, malformed lengths and
  broadcasts for commands/query.

Not implemented in this stage: ESP-NOW/Packet Interface, dual gateway,
streaming/config transfer, discovery client, local LightHub item host,
OTA/admin/raw actions, command-execution acknowledgement. See
`protocol/README.md` and the v1.1 requirements for the planned later stages.

## YAML

```yaml
external_components:
  - source:
      type: local
      path: components  # relative to the device YAML
    components: [lighthub]

canbus:
  - platform: esp32_can
    id: can_bus
    can_id: 0x000
    use_extended_id: true
    bit_rate: 50KBPS
    tx_enqueue_timeout: 0ms
    rx_pin: GPIO35
    tx_pin: GPIO5

lighthub:
  id: lh_bus
  canbus_id: can_bus
  controller_id: 12        # optional local source ID; 0 disables responses/heartbeat
  status_timeout: 120s
  heartbeat_interval: 30s

switch:
  - platform: lighthub
    name: Hall light
    lighthub_id: lh_bus
    controller_id: 21     # remote LightHub device
    item_id: 1
    send_suffix: cmd

sensor:
  - platform: lighthub
    name: Hall temperature
    lighthub_id: lh_bus
    controller_id: 21
    item_id: 8
    suffix: val
    value_type: tens

number:
  - platform: lighthub
    name: Hall thermostat setpoint
    lighthub_id: lh_bus
    controller_id: 21
    item_id: 5
    value_type: tens
    suffix: set
    send_suffix: set
    min_value: 5
    max_value: 35
    step: 0.5
```

`esphome/tests/can-only.yaml` is a compile fixture for all platforms and
actions, without Wi-Fi. Use `esphome/lighthub-can.yaml` for Home Assistant.

## Entity mapping

All entities require explicit `controller_id`, `item_id`, optional `subitem`
(default 63 = none) and optional status `suffix` filter. Omitting `suffix`
accepts any status suffix. Ordinary LightHub reports often have suffix 0,
even for commands sent with `send_suffix: cmd`. Suffix and command names accept protocol names
(`cmd`, `set`, `val`, `del`, ..., `toggle`, `on`, `off`, `rest`, ...) or raw
integers.

| Platform | Incoming | Outgoing |
|---|---|---|
| `switch` | ON/XON/AUTO/FAN_ONLY/HEAT_COOL/HEAT/COOL/DRY → true; OFF/HALT → false | `COMMAND_ON`/`COMMAND_OFF`, ST_VOID |
| `sensor` | scalar `value_type` (`auto`, `tens`, `float`, `int32`, `uint32`, `percents255`) | — |
| `binary_sensor` | command mapping, or numeric fallback when `value_type` is explicit | — |
| `button` | — | configured `command`, default `toggle` |
| `number` | scalar selected by required `value_type` | value with selected storage type, `COMMAND_VOID`, default compatibility suffix `set` |

`tens` uses scale 100. `float` uses IEEE-754 binary32. `percents255` is raw
0..255. Colors and `ST_STRING` are not coerced to numerics.

Entities are **observed state only**: write/control never publishes optimistic
state. Status reports from the device update the entity; a command only proves
that the CAN driver accepted a frame for TX (not delivery or execution).

### Freshness limitation

Each mapping tracks its own last valid status and `status_timeout`:

- `sensor` publishes NaN on timeout;
- `binary_sensor` clears its state;
- `switch`/`number` clear internal validity without publishing a fabricated
  OFF/zero value.

ESPHome 2026.12.2 exposes no per-entity unavailable flag on the native API for
all these domains. A dedicated item-valid diagnostic entity/trigger is still
required for HA-level unavailable indication; current limitations are not
hidden by fake values.

## Actions

Actions are synchronous. Address and payload values are templatable; `value_type`
is static. Set `tx_enqueue_timeout: 0ms` on `esp32_can` for nonblocking TX.

```yaml
api:
  actions:
    - action: read_hall_relay
      variables:
        target: int
      then:
        - lighthub.request_capabilities:
            lighthub_id: lh_bus
            controller_id: !lambda "return target;"
        - delay: 1s
        - lighthub.request_status:
            lighthub_id: lh_bus
            controller_id: !lambda "return target;"
            item_id: 1
            suffix: cmd
```

- `lighthub.request_capabilities`: sends targeted capabilities request.
- `lighthub.request_status`: sends `itemQuery` only if cached capabilities
  advertise `CAP_ITEM_QUERY`; immediately refuses unknown/unsupported peers.
- `lighthub.send_command`: sends legacy itemCommand; target 0 (broadcast) is
  refused. Optional `suffix` (default `cmd`), `arg_type` (0..11),
  `parameter` (raw uint32 bits), and `command` name/int.
- `lighthub.set_value`: encodes a templatable numeric value with explicit
  `value_type` (`tens`, `float`, `int32`, `uint32`, `percents255`) and sends
  it with `COMMAND_VOID`, default suffix `set`.

No action retry or external application ACK is added. Repeated TOGGLE and
repeated identical status frames are delivered without fingerprint dedupe.

## Verification

```sh
clang++ -std=c++11 -Wall -Wextra -Werror \
  protocol/tests/test_protocol.cpp -o /tmp/lh_protocol_test
/tmp/lh_protocol_test
python3 protocol/tests/test_protocol.py
clang++ -std=c++17 -Wall -Wextra -Werror -Iesphome/tests/host \
  -Iesphome/components/lighthub esphome/tests/test_gateway.cpp \
  esphome/components/lighthub/lighthub.cpp -o /tmp/lh_gateway_test
/tmp/lh_gateway_test

# ESPHome 2026.12.2
esphome config esphome/tests/can-only.yaml
esphome compile esphome/tests/can-only.yaml

~/.platformio/penv/bin/pio run -e esp32-wifi -e lighthub21 -e stm32-noip
```

Current evidence: host vectors PASS, ESPHome YAML validation PASS, ESP32/IDF
compile PASS, LightHub ESP32/DUE/STM32 firmware builds PASS. No hardware CAN
captures or bus tests were run in this environment.
