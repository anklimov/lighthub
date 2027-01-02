# LightHub external component for ESPHome

Target: **ESPHome 2026.12.2**. Wire contract: **LightHub protocol 1.1**
(`lighthub_protocol.h`, also used by LightHub firmware through
`protocol/lighthub_protocol.h`).

[Use cases and sequence diagrams](../../README.en.md) · [Русский](../../README.md) ·
[Device Builder YAML](../../lighthub-can.yaml) ·
[Waveshare LVGL panel](../../lighthub-panel.yaml) ·
[Two ESPHome boards on CAN](../../examples/README.md)

## Implemented scope

CAN-only command/status gateway, native ESPHome entities, an experimental
ESP-NOW-only endpoint and a single CAN↔ESP-NOW dual gateway:

- receives legacy 8-byte `itemCommand` status reports (status=1) and delivers
  them to explicitly mapped entities;
- sends legacy `itemCommand` commands to one explicit non-zero target;
- sends `itemQuery` only after a remote controller returned capabilities with
  `CAP_ITEM_QUERY`; no RTR fallback and no invented status query;
- handles `capabilities` requests directed to the local controller ID and
  caches remote capability responses in a bounded table;
- sends `UpTime` (CAN, and `FreeHeap` on ESP32) heartbeat metrics when a local
  `controller_id` is configured;
- announces its own `discovery_mac` to the master as ESPHome target profile 2
  on boot/bus recovery and every 5 minutes, correlates the reply with
  `controller_id`/config CRC and latches a mismatch; a matching reply refreshes
  local statuses once;
- monitors configured devices passively, observes discovery, uptime, heap,
  maintenance modes and address conflicts; schedules bounded status refreshes;
- exports typed hooks for discovery, metrics, capabilities, device lifecycle
  including radio sessions, local item commands and explicit status reports;
- rejects RTR, standard IDs, reserved identifier bits, malformed lengths and
  broadcasts for commands/query.

The radio part uses the candidate v1 application envelope over the upstream
ESPHome `packet_interface` (unicast ESP-NOW, XXTEA + rolling code, HDLC
reliability, session). It is a laboratory profile: the wire contract is not
frozen and has not yet been interoperated with LightHub firmware. Config/OTA
streaming, active address assignment, general LightHub item host,
OTA/admin/raw actions and command-execution acknowledgement are not implemented.
See the [wire format](../../../protocol/README.md) and [radio profile](#radio-endpoint-and-single-dual-gateway).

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
  devices:
    - controller_id: 21
      device_timeout: 90s
      # mac: "DE:54:71:48:17:2E"  # Wait for the master's matching lookup reply.
  on_device_restart:
    - lighthub.refresh:
        lighthub_id: lh_bus
        controller_id: !lambda return controller_id;
        item_id: 1

switch:
  - platform: lighthub
    id: hall_light
    name: Hall light
    lighthub_id: lh_bus
    controller_id: 21     # remote LightHub device
    item_id: 1
    send_suffix: cmd
    require_fresh_status: true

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

## Device monitoring and local automations

`devices` is optional and scoped to this CAN bus. List every controller for
which you need lifecycle events and address protection. Existing ID-only
configurations without this list still work. IDs must be unique, remote and
nonzero. A configured logical `mac` must be unique and requires a matching
assignment before commands, reads or item reports are admitted. Do not set it
for a static node that never uses discovery. A panel started after assignment
must wait for the next observed reply if MAC pinning is enabled.

Without a pin, operation by ID is possible immediately. On observing an
assignment the component remembers the MAC for this boot. A different MAC at
the same ID or the same MAC at a different ID latches a conflict. Correct
the mapping and restart the panel. This detects observed inconsistencies;
CAN does not authenticate senders. A request has no device ID; eight slots
match requests to replies by MAC for 5 s. The response subject is the full
configuration CRC. An unknown extension is not proof of application mode.
Known boot/recovery blocks commands and reads until an explicit app lookup
and matching assignment. The component never answers another peer's lookup;
with `discovery_mac` configured it sends its own request (ESPHome target 2)
and matches the master's reply within 5 s.

`device_timeout` defaults to 90 s; choose at least three heartbeat periods.
Activity and channel state have independent clocks. A drop in `UpTime`,
rediscovery, device timeout, detected bus-off or conflict clears previous
item validity, capabilities and scheduled reads. A drop in the firmware's
millis-based uptime at rollover also causes this conservative reset.
`id(lh_bus).get_device(21)` returns a pointer or `nullptr` for unlisted IDs;
check `has_uptime` / `has_heap` before reading `uptime` (s) / `free_heap` (B).
These are last samples, not measurements refreshed by item reports.

| Hook | Arguments / meaning |
|---|---|
| `on_device_online`, `on_device_offline` | `controller_id` on monitored activity transitions |
| `on_device_restart`, `on_device_mode_change`, `on_device_conflict` | `controller_id`; inspect `get_device()` for details |
| `on_item_status` | `x` by value: `source_device`, `item`, `subitem`, `suffix`, `command`, `arg_type`, `parameter`, `cmd_effect`, `cmd_param`, `received_ms`. All accepted reports, including unmapped channels and repeated values; filter before acting. |
| `on_item_stale` | On a mapped switch, sensor, binary_sensor or number; once when valid status becomes stale |
| `on_command_failed` | `controller_id`, `item_id`; synchronous local rejection, not a delivery timeout. Do not retry commands here. |

```yaml
condition:
  and:
    - lighthub.item_available: hall_light
    - lighthub.device_online: {lighthub_id: lh_bus, controller_id: 21}
    - lighthub.route_available: {lighthub_id: lh_bus, controller_id: 21}
```

`device_online` means recent activity, even from a bootloader. `device_in_app`
requires an explicit app observation and online state. `route_available`
checks transport and addressing, not freshness or delivery. `has_capability`
takes the same arguments plus a `mask` (all bits required, e.g. `1` for query).
`item_available` uses the last matching, decodable status for that entity.
`require_fresh_status: true` on `switch` / `number` enforces validity at write
time, including monitored device freshness. Default false for legacy setups.
Action-only bindings have no associated entity; guard them in the automation.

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
| `light` (RGB) | `ST_RGB`/`ST_RGBW` (`b,g,r,w` bytes), `ST_HSV255` and ON/OFF commands | `COMMAND_RGB` with `ST_RGB`, default suffix `rgb`; OFF uses `COMMAND_OFF`/`cmd` |

`light` is observed-state only: incoming status updates the entity, and an ESPHome
/HA command sends one frame but does not keep the requested color as confirmed.
The next status is authoritative; stale status blocks new output. `gamma_correct`
defaults to `1.0` for raw protocol values. Optional status `suffix` filter works
as for other entities; omit it when the controller reports RGB status with
`none`. RGBW white is ignored on this RGB entity.

`tens` uses scale 100. `float` uses IEEE-754 binary32. `percents255` is raw
0..255. Colors and `ST_STRING` are not coerced to numerics.

Entities are **observed state only**: write/control never publishes optimistic
state. Status reports from the device update the entity; a command only proves
that the CAN driver accepted a frame for TX (not delivery or execution).

### Freshness and Native API

Each mapping tracks its own last valid status and `status_timeout`:

- `sensor` publishes NaN on timeout;
- `binary_sensor` clears its state;
- `switch`/`number` clear internal validity without publishing a fabricated
  OFF/zero value.

ESPHome 2026.12.2 exposes no per-entity unavailable flag on the native API for
all these domains. The [HA example](../../lighthub-can.yaml) publishes separate
diagnostic entities for device activity, relay freshness, conflict and metrics.

## Local RGB item driven by a LightHub master

The reverse direction is also available: give the ESP32 its own nonzero
`controller_id` and bind root items to local ESPHome RGB lights. This is for
`HA -> master -> CAN -> ESP32 LED`; the master must address the ESP32 static
ID and item number in its `can.conf` / MQTT mapping.

```yaml
lighthub:
  id: lh_bus
  canbus_id: can_bus
  controller_id: 30          # unique on this CAN segment
  local_items:
    - item_id: 1
      light_id: onboard_rgb_strip

light:
  - platform: esp32_rmt_led_strip
    id: onboard_rgb_strip
    name: Onboard RGB
    internal: true           # controlled through the LightHub master
    pin: GPIO48
    num_leds: 1
    chipset: WS2812
    channel_colors: GRB
    restore_mode: ALWAYS_OFF
    gamma_correct: 1.0
    default_transition_length: 0s
```

Only targeted `status=0` commands to this local `controller_id`, root
`subitem=63`, and a registered item are accepted. Broadcast, wrong ID, and
unknown items are ignored. The local ESPHome light is updated through normal
`LightState`; `internal: true` avoids exposing a second HA entity beside the master.

| Master MQTT command | CAN value | Local result |
|---|---|---|
| `/cmd` `ON`, `OFF`, `TOGGLE` | channel command | switch power, preserving color and brightness |
| `/set` `120,100` | `ST_HS` | green, keeping brightness |
| `/set` `64` | numeric, normally `ST_INT32` | keep color, brightness 64/255; zero switches off |
| `/set` `240,100,128` | `ST_HSV255` | blue at 128/255 |
| `/rgb` `32,0,0` | `ST_RGB` or `ST_RGBW` (white ignored) | red at 32/255 |

On boot, after bus recovery, on local changes and after addressed commands,
the component reports the resulting `LightState` once per loop at most.
One `itemCommand(status=1)` contains `COMMAND_ON` or `COMMAND_OFF`, suffix
`none`, and the stored color and level as `ST_HSV255`. The master publishes
`ON`/`OFF` to `<root>/s_out/<item>/cmd` and `h,s,v` to `<root>/s_out/<item>/set`.
Studio's HS discovery templates read fields 0,1 for color and 2 for brightness
(scale 255). `COMMAND_RGB` would suppress the master's `/cmd` publication.
This static local item does not retry, perform lookup, download configuration,
or handle OTA or RTR.

## Local sensor and BOOT bench

The [ESP32-S3 package](../../packages/s3-can-bench.yaml) merges into an
existing `lighthub` bus named `lh_bus` with nonzero `controller_id`. It adds
the chip temperature (not ambient temperature) and a GPIO0 button without
changing the LED mapping. For an existing `controller_id: 30`:

```yaml
packages:
  can_bench: !include packages/s3-can-bench.yaml
```

The package uses this read-only binding:

```yaml
lighthub:
  local_items:
    - item_id: 2
      sensor_id: s3_chip_temp
      value_type: celsius
```

Each finite post-filter sample sends a root `itemCommand(status=1)`,
`CMD_VOID`, `S_VAL`, with `ST_FLOAT` (default) or `ST_FLOAT_CELSIUS`
(`celsius`). No unit conversion is performed. No cached sample is replayed
after a bus failure. Sensor and light item IDs must be unique on this node.

1. Add `"esp_s3_chip_temp": [[20, 2], 0]` beside the LED under the ESP's
   `can.conf` entry on the master. Type 20 is a numeric slot on the master;
   the ESPHome sensor, not a local counter, supplies the measurement.
2. Apply the master's config. In Studio choose the **temperature** template
   for that CAN item and set the state topic to
   `<root>/s_out/esp_s3_chip_temp/val`. Expect `0x111E00BF` every 30 s
   followed by a numeric MQTT reading.
3. Wait for a fresh root status from 13:112 (`0x110D1C3F`), then press BOOT
   on the running board. A debounced press requests a single `0x010D1C3F`
   with `04 00 01 00 00 00 00 00`. A periodic numeric report (including
   `CMD_DISABLE` + `ST_INT32`) proves freshness, not power state. Check the
   target and its next status separately. No action on release, hold, startup,
   stale status, or a blocked route. No HA or Wi-Fi required for the press.

## Local items beyond RGB

`local_items` maps an ESPHome entity to a root item owned by this
`controller_id`. Item IDs must be unique per node. Readable items accept
targeted `itemQuery` for a stored state (`0`), command (`cmd`) or parameter
(`set`) when available. Sensor samples are pushed on update; command-only
automations publish explicitly. Neither supplies a stored query response.

| Entity key | Published status | Accepted addressed command |
|---|---|---|
| `sensor_id` + `value_type` | `CMD_VOID`, `S_VAL`, encoded scalar (`float` default) | — |
| `binary_sensor_id` | ON/OFF command, no packet until it has state | — |
| `switch_id` | ON/OFF command on state changes | `ON`/`OFF`/`TOGGLE`, suffix `none`/`cmd` |
| `number_id` + `value_type` | current value, `S_SET` | `CMD_VOID`, `S_SET`, scalar within entity range |
| `light_id` (+ `rgbw: true`) | ON/OFF + `ST_HSV255` (or `ST_RGBW` with white) | see RGB section; RGBW accepts `ST_RGBW`, `ST_RGB`, `ST_HS`, `ST_HSV255`, numeric brightness |
| `on_command` automation | `lighthub.report_status` action; no automatic state | target item callback receives the payload |

Sensor samples are published only for finite post-filter values, without replay
after bus failures. `rgbw: true` also requires `rgbw: true` on the observed
`light` platform so incoming RGBW status updates include white. For command-only
items register the item and call the `lighthub.report_status` action:

```yaml
lighthub:
  local_items:
    - item_id: 4
      on_command:
        - if:
            condition:
              lambda: return x.cmdCode == 4;
            then: {script.execute: fan_toggle}

# automation action
- lighthub.report_status:
    lighthub_id: lh_bus
    item_id: 4
    command: on
    suffix: cmd
```

`report_status` validates the item is registered, the command/storage types
are sane, and floats are finite.

Typed hooks (all payloads are copies; no borrowed packet memory):

- `on_discovery` → `x.mac`, optional `id`/`controller_id`, `config_crc`,
  `extended`, `profile` for lookup requests/replies;
- `on_metric` → `controller_id`, `metric_id`, `value`;
- `on_capabilities` → `controller_id`, `major`, `minor`, `flags`;
- `on_radio_connected` / `on_radio_disconnected` → `controller_id`;
- `on_command` on a local item → `x` as `ItemCommandPayload`.

## Radio endpoint and single dual gateway

The radio profile runs over ESPHome's triangular `packet_interface` stack;
the component never implements cryptography, reliability or sessions itself.
A CI fixture and a pair of bench configurations live in `tests/`:

```yaml
espnow:
  channel: 6
  auto_add_peer: false
  peers: ["02:00:00:00:00:31"]

packet_interface:
  - platform: espnow
    id: unicast_pi
    peer_address: "02:00:00:00:00:31"
    encryption: {key: !secret lighthub_bench_key, rolling_code_enable: true}
    reliability: {type: hdlc}
    session:

lighthub:
  id: lh_bus
  controller_id: 32
  discovery_mac: "02:00:00:00:01:32"   # optional local discovery identity
  radio_peers:
    - packet_interface_id: unicast_pi
      controller_id: 31                # logical CAN ID of the peer/gateway
      targets: [31]                    # devices this node may command over radio
      subscriptions: [31]              # devices whose status reports it accepts
      allow_downlink: true
```

- Without `canbus_id` the component is an ESP-NOW-only endpoint: exactly one
  `radio_peers` entry, no CAN. With `canbus_id` it is a dual gateway and must
  be the only gateway on that CAN segment.
- Every peer uses unicast ESP-NOW with XXTEA, rolling code, HDLC and session,
  `espnow.auto_add_peer: false`, its own MAC and key; envelope is the 18-byte
  candidate v1 (`lighthub_frame.h`), checked against [reference_codec.py](../../tests/reference_codec.py).
- Radio → CAN publishes a peer's own status only when `publish_to_can: true`
  and the frame has `hop=1`; CAN → radio forwards only configured
  `subscriptions` for status and `targets` for commands, with one residue-free
  TX per transport, never RF-to-RF and never back to the same transport.
- `lookup_mac` on a peer pins the logical MAC expected in gateway lookup
  requests; replies are matched to pending requests by MAC for 5 s and a
  mismatch latches a conflict. MAC-pinned `devices` are rejected on an
  endpoint. Commands never fall back to CAN when radio is unavailable.
- Per-peer RX queue is four frames, one packet processed per loop, entries
  older than 250 ms are dropped and counted. Session reset invalidates device
  and item state; no cached item status is replayed.
- Upstream `packet_interface` currently gives `send_to_interface()` a single
  in/out buffer and its session layer swaps buffers; this profile must be
  stress-tested against the pinned ESPHome release before deployment.

Compile fixtures: `tests/radio-only.yaml` (endpoint), `tests/dual-gateway.yaml`
(no display), `tests/panel-rf.yaml` (Waveshare panel without CAN) and
`tests/panel-dual.yaml` (Waveshare panel + bridge). `tests/radio-base.yaml`
defines the sensor/peer test pair.

## Actions

Actions submit work synchronously. `refresh` schedules reads in the component
loop. `value_type` is static. Set `tx_enqueue_timeout: 0ms` on `esp32_can`.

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

- `lighthub.refresh`: `controller_id`, `item_id` (both templatable), optional
  `suffix` (0, `cmd` or `set`). Only root items. Up to eight pending reads;
  duplicates coalesce. One probe per queued group on a controller. Require
  a new compatible capability response within 1.5 s, then query. At most
  one scheduled TX per 100 ms. No polling unless scheduled by the caller.
- `lighthub.request_capabilities`: sends targeted capabilities request.
  The cache holds eight responses for at most 120 s.
- `lighthub.request_status`: sends `itemQuery` only if cached capabilities
  advertise `CAP_ITEM_QUERY`; immediately refuses unknown/unsupported peers.
- `lighthub.send_command`: sends legacy itemCommand; target 0 (broadcast) is
  refused. Optional `suffix` (default `cmd`), `arg_type` (0..11 or storage
  name), `parameter` (raw uint32 bits), `cmd_effect`/`cmd_param` (reserved
  bytes, default 0), and `command` name/int.
- `lighthub.report_status`: publishes a validated status for a registered
  local command item (`item_id`, `command`, `arg_type`, `parameter`,
  `cmd_effect`, `cmd_param`, `suffix` default `none`).
- `lighthub.set_value`: encodes a templatable numeric value with explicit
  `value_type` (`tens`, `float`, `celsius`, `fahrenheit`, `int32`, `uint32`,
  `percents255`) and sends it with `COMMAND_VOID`, default suffix `set`.

No action retry or external application ACK is added. Repeated TOGGLE and
repeated identical status frames are delivered without fingerprint dedupe.
The component RX ring holds 16 frames and drains up to eight per loop.
Config and OTA traffic are filtered before enqueue. `get_counters()` exposes
`rx_queue_dropped`, `filtered`, `bus_off`, `conflicts`, `refresh_dropped`
and TX/validation counters. Hardware/driver RX queues have their own limits.

## Verification

```sh
clang++ -std=c++11 -Wall -Wextra -Werror \
  protocol/tests/test_protocol.cpp -o /tmp/lh_protocol_test
/tmp/lh_protocol_test
python3 protocol/tests/test_protocol.py
clang++ -std=c++17 -DUSE_LIGHT -Wall -Wextra -Werror -fsanitize=address,undefined \
  -Iesphome/tests/host -Iesphome/components/lighthub \
  esphome/tests/test_gateway.cpp esphome/components/lighthub/lighthub.cpp \
  -o /tmp/lh_gateway_test
/tmp/lh_gateway_test
clang++ -std=c++17 -DUSE_LIGHTHUB_RADIO -Wall -Wextra -Werror \
  -fsanitize=address,undefined -Iesphome/tests/host -Iesphome/components/lighthub \
  esphome/tests/test_radio.cpp esphome/components/lighthub/lighthub.cpp \
  esphome/components/lighthub/radio.cpp -o /tmp/lh_radio_test
/tmp/lh_radio_test
clang++ -std=c++17 -DUSE_LIGHTHUB_RADIO -DLIGHTHUB_RADIO_ONLY -Wall -Wextra -Werror \
  -fsanitize=address,undefined -Iesphome/tests/host -Iesphome/components/lighthub \
  esphome/tests/test_radio.cpp esphome/components/lighthub/lighthub.cpp \
  esphome/components/lighthub/radio.cpp -o /tmp/lh_endpoint_test
/tmp/lh_endpoint_test

# ESPHome 2026.12.2 (tests/secrets.yaml is required for radio fixtures)
esphome config esphome/tests/can-only.yaml
esphome compile esphome/tests/can-only.yaml esphome/lighthub-panel.yaml \
  esphome/tests/panel-can.yaml esphome/tests/radio-only.yaml \
  esphome/tests/dual-gateway.yaml esphome/tests/panel-rf.yaml \
  esphome/tests/panel-dual.yaml

~/.platformio/penv/bin/pio run -e esp32-wifi -e lighthub21 -e stm32-noip
```

Current evidence: host vectors PASS (CAN gateway with/without `USE_LIGHT`,
radio dual gateway and radio-only endpoint, ASan/UBSan), ESPHome 2026.12.2
YAML validation and ESP-IDF 6.1.1 compiles PASS for all compile fixtures,
ESP32-S3 player build PASS. The wireless bench has not been run on two
physical boards yet and no interoperable LightHub radio peer exists yet; CAN
hardware checks were limited to the ESP32-S3 master bench. See the
[panel checks](../../tests/PANEL_TESTS.md) and [synthetic vectors](../../tests/GOLDEN_VECTORS.md).
