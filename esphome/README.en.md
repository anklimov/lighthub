# ESPHome and LightHub: direct control over CAN

**English** · [Русский](README.md) · [YAML examples](examples/README.en.md) · [Component reference](components/lighthub/README.md)

**The switch by the door, the light output in the cabinet and the bedside display can be on three different boards.** Press the switch and the display shows `ON` when the output reports it. Turn the light off at the cabinet and the display follows. This path works without Wi-Fi, MQTT or Home Assistant.

The `lighthub` external component gives ESPHome devices a shared language over CAN. **You can start with two ESP32s, both running ESPHome.** Expose an output on one and use it as an ordinary YAML `switch` on the other. If you already have LightHub, the same bindings connect its relays and automation to ESPHome displays, sensors and lights.

| What you have | What you can do | Start here |
|---|---|---|
| Two ESP32 boards | Control an output without a server or a LightHub master | [Button and LED](#1-two-esphome-boards) |
| A LightHub or LightSpot relay | Add a touchscreen that also reflects wall switch activity | [LVGL panel](#2-an-esphome-panel-and-a-lighthub-relay) |
| A LightHub master and ESPHome devices | Bring sensors and lights into an existing installation through the master | [ESPHome node](#3-esphome-devices-behind-a-lighthub-master) |
| CAN and Home Assistant | Observe channels via the ESPHome Native API without MQTT | [Gateway](#4-home-assistant-without-mqtt) |

## What the protocol adds

ESPHome's `canbus` sends and receives frames. Normally you decide which identifier means “hall light”, how to encode brightness and when a reading becomes stale. With `lighthub` the nodes share these conventions. You bind **items** in YAML and the component handles the frames.

* **Each item has an address.** `21:1` means `controller_id: 21`, `item_id: 1`. Only the owner needs to know that the LED is on GPIO23. Other boards use the address.
* **Commands target one owner. Status is visible to every listener on the bus.** A local button produces the same status as a remote command. You can add another display without editing the output node.
* **Values have types.** Use ESPHome `switch`, `binary_sensor`, `sensor`, `number`, `light` and `button` entities in automations. A setpoint (`set`) and a measurement (`val`) are distinct even on the same item.
* **Device activity and item freshness are separate.** An uptime report does not refresh the relay state. Sending a command does not change the observed state. A status reports the owner's logical state, not a physical measurement of the contacts.

[Protocol 1.1](../protocol/README.md) encodes the address, message type and command/status bit in the 29-bit CAN identifier. An `itemCommand` carries eight data bytes. For `21:1`, the command ID is `0x0115007F` and the status ID is `0x1115007F`. Devices can report changes without polling. When needed, `lighthub.refresh` checks `capabilities` and issues `itemQuery` only if supported. Reading a snapshot does not trigger a new measurement.

## 1. Two ESPHome boards

**Workshop light.** Board A owns the LED and a local button. Board B has a second button by the door. Static YAML addresses let both boards start without a LightHub controller or a network.

```mermaid
sequenceDiagram
    participant B as B · door button
    participant A as A · output 21:1
    B->>A: capabilities request
    A-->>B: itemQuery supported
    B->>A: itemQuery 21:1
    A-->>B: OFF status
    Note over B: Door button pressed
    B->>A: ON command for 21:1
    A->>A: Set GPIO23 high
    A-->>B: ON status
    Note over A: Local button pressed
    A->>A: Set GPIO23 low
    A-->>B: OFF status
    Note over B: Log the status without echoing a command
```

Here B starts while A is already running. A press without fresh state requests a read instead of guessing. [Wire and test the pair](examples/README.en.md) · [A: output](examples/can-only.yaml) · [B: button](examples/automations.yaml).

## 2. An ESPHome panel and a LightHub relay

**Bedroom light.** LightHub still handles the wall switch. ESPHome adds an LVGL touchscreen. An output with the same `21:1` address also works with board B from the first example.

```mermaid
sequenceDiagram
    actor U as Resident
    participant P as ESPHome panel
    participant L as LightHub · relay 21:1
    L-->>P: OFF status
    U->>P: Tap ON
    P->>L: ON command
    alt Expected status received
        L-->>P: ON status
        P-->>U: Show ON
    else No matching status within 3 seconds
        P-->>U: Not confirmed, no automatic retry
    end
    U->>L: Switch off at the wall
    L-->>P: OFF status
    P-->>U: Show OFF
```

The [Waveshare 4.3B-BOX panel](lighthub-panel.yaml) starts without a network and disables controls when state goes stale. A LightSpot that gets its configuration from a master still needs that master at startup. Copy `lighthub-panel.yaml`, `packages/` and `components/lighthub/`. Set `remote_id`, `relay_id` and `relay_name`. [Panel wiring (RU)](docs/LOCAL_PANEL.md) · [Export panel bindings from Studio](../documentation/integrations/lighthub_studio.en.md#esphome).

## 3. ESPHome devices behind a LightHub master

**A light strip and a sensor on one ESP32-S3.** Keep LED drivers, sensor filters and local actions in ESPHome. The master maps numbered items to names, and Studio can publish them to Home Assistant. Only the master needs IP connectivity.

```mermaid
sequenceDiagram
    participant E as ESPHome · node 30
    participant M as LightHub master
    participant H as Home Assistant via MQTT
    E->>M: CAN 30:2, temperature in °C
    M-->>H: Sensor reading
    H->>M: Set color and brightness
    M->>E: CAN 30:1, light command
    E->>E: Update local LightState
    E-->>M: ON status and HSV
    M-->>H: Update cmd and set
```

The [RGB example](components/lighthub/README.md#local-rgb-item-driven-by-a-lighthub-master) drives `30:1`. The [S3 package](packages/s3-can-bench.yaml) publishes **chip temperature** on `30:2`. For room temperature, bind a room sensor's `sensor_id` instead.

For [Studio discovery](../documentation/integrations/lighthub_studio.en.md#esphome), set a unique `discovery_mac` and a matching nonzero `controller_id` in YAML and the master's `can.conf`. ESPHome nodes advertise `target=2`. Use ESPHome to build, configure and update them.

## 4. Home Assistant without MQTT

**Monitor an existing relay.** A separate ESP32 reads CAN status and exposes it via the Native API. The wall switch and relay continue to operate locally when the server is down.

```mermaid
sequenceDiagram
    participant L as LightHub
    participant G as ESPHome gateway
    participant H as Home Assistant
    L-->>G: Wall switch, status 21:1 ON
    G-->>H: Native API — Relay observed ON
    Note over G,H: Control is enabled separately
    H->>G: Test relay OFF
    G->>L: CAN — OFF command
    L-->>G: Status 21:1 OFF
    G-->>H: Native API — Relay observed OFF
```

Copy [lighthub-can.yaml](lighthub-can.yaml) and `components/lighthub/` to your ESPHome directory. Set the target and pins, then supply `wifi_ssid`, `wifi_password` and `lighthub_api_key` in `secrets.yaml`. Start with `Relay observed`, `Read capabilities` and `Read relay status`. The optional control switch is commented out. If MQTT already exposes the channel, choose one integration to avoid duplicates. [Detailed gateway checks (RU)](README.md#шлюз-в-home-assistant).

All four scenarios use wired CAN at 50 kbit/s with extended IDs. [ESP-NOW and the CAN ↔ ESP-NOW bridge](examples/README.en.md#esp-now) are separate experimental profiles.
