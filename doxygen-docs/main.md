# LightHub 5.1.0 — Developer reference

[User guides](https://github.com/anklimov/lighthub/blob/master/documentation/README.en.md) ·
[Документация](https://github.com/anklimov/lighthub/blob/master/documentation/README.md) ·
[Source](https://github.com/anklimov/lighthub) ·
[Changelog](https://github.com/anklimov/lighthub/blob/master/CHANGELOG.md)

LightHub is a flexible open-source smart home controller firmware for Arduino Mega 2560,
Arduino Due, ESP8266, ESP32, ESP32-C3, STM32, NRF52840 and M5Stack boards.

It turns a microcontroller into an MQTT-enabled controller for:

- lighting (relays, PWM/DMX dimmers, RGB/RGBW/RGBWW, addressable NeoPixel strips);
- HVAC (thermostats, PID underfloor heating, multizone ventilation `VENTS`, Haier AC);
- irrigation (autonomous sprinkler controller with tank level management);
- meters (Mercury energy meters, generic counters);
- sensors (1-Wire, DHT, CCS811, HDC1080, analog inputs);
- integration buses: Modbus RTU, CAN (lightspot), 1-Wire, UART bridges.

## Find an API

| Task | Start with | What to look for |
|---|---|---|
| Trace a command | @ref Item, @ref itemCmd, @ref abstractOut | Parse the payload, dispatch to a channel driver and publish status. |
| Implement a driver | @ref out_pid, @ref out_Modbus, @ref out_pwm, @ref out_dmx | Configuration, polling, timeouts and output handling. |
| Save configuration | @ref systemConfig, @ref flashStream, @ref pagedflash | System settings, JSON files and persistent records on STM32 and Nordic boards. |
| Decode CAN frames | @ref canDriver, @ref lighthub_protocol | Extended IDs, typed payloads, discovery, capabilities and status queries. |
| Inspect a node from Studio | @ref can_events, @ref can_http, @ref can_node | MQTT events on `$can` and HTTP node information. |
| Follow a LightSpot update | @ref lightspot::Upload, @ref lightspot_app | Master transfer state and application-side CAN handling. |
| Connect ESPHome devices | @ref esphome::lighthub::LighthubComponent, @ref esphome::lighthub::DeviceInfo | Local items, remote entities, activity, address conflicts and status freshness. |

This index combines optional features. Actual availability depends on the
[PlatformIO environment](https://github.com/anklimov/lighthub/blob/master/platformio.ini)
and the controller's `/api/v1/info` response.

## Follow a CAN command

For a light on controller 21, item 1, the command ID is `0x0115007F`.
The owner changes the output and reports its state with ID `0x1115007F`.
An ESPHome panel can observe that same status when a wall switch changes the light.
Queuing a command does not confirm execution. A fresh uptime metric does not
refresh the last known state of the light.

The [CAN 1.1 wire format](https://github.com/anklimov/lighthub/blob/master/protocol/README.md)
defines the 29-bit identifier and eight-byte command payload. A reader checks
`capabilities` before using `itemQuery` to request a stored status.
See the ESPHome sequence diagrams and two-board example:
[English](https://github.com/anklimov/lighthub/blob/master/esphome/README.en.md) ·
[Русский](https://github.com/anklimov/lighthub/blob/master/esphome/README.md).

## С чего начать разработчику

Команда от кнопки или MQTT попадает в @ref Item, а драйвер канала управляет выходом.
Для обмена между платами начните с @ref canDriver и @ref lighthub_protocol.
Две ESP32 с ESPHome могут обмениваться командами и состояниями по CAN без мастера.
При подключении к LightHub мастер передаёт события в MQTT и обслуживает узлы LightSpot.

- [Настройка Studio](https://github.com/anklimov/lighthub/blob/master/documentation/integrations/lighthub_studio.md) · [HTTP API v1](https://github.com/anklimov/lighthub/blob/master/documentation/core/studio_api.md)
- [Пример с двумя ESP32](https://github.com/anklimov/lighthub/blob/master/esphome/examples/README.md) · [Обновление LightSpot по CAN](https://github.com/anklimov/lighthub/blob/master/documentation/integrations/can_ota.md)
- [Выбор прошивки по плате](https://github.com/anklimov/lighthub/blob/master/compiled/README.md) · [Диагностика Modbus](https://github.com/anklimov/lighthub/blob/master/documentation/integrations/modbus_setup.md)

## Core concepts

- **Item** (`item.h`) — a virtual channel of a given type (`CH_*`, 0..23) with arguments,
  current value and last command. External commands enter through Item::Ctrl().
- **Suffix** (`suffix_P` in `item.h`) — the topic suffix that selects the action:
  `cmd`, `set`, `val`, `del`, `HSV`, `RGB`, `fan`, `mode`, `ctrl`, `hue`, `sat`, `temp`, `raw`.
- **Command** (`itemCmd.h`) — the payload action: `ON`, `OFF`, `TOGGLE`, `INCREASE`, `DECREASE`,
  `ENABLE`, `DISABLE`, `FREEZE`, `UNFREEZE`, `AUTO`, `HEAT`, `COOL`, `DRY`, `FAN_ONLY`, ...
- **MQTT topics** — `root/[id|bcst|out]/item/[subitem/]suffix` (defaults: `myhome/in`, `myhome/s_out`).
- **Drivers** (`modules/out_*.cpp`) — one class per channel type; `Setup()` parses JSON config,
  `Ctrl()` handles commands, `Poll()` publishes status.
- **Inputs** (`inputs.cpp`) — buttons (single/double/triple/long presses), analog inputs,
  rotary encoder (`T:32`), DHT/CCS811/HDC1080 sensors.
- **CAN** (`candriver.cpp`) — 50 kbit/s bus for LightSpot, ESPHome and other
  controllers. Configuration download and signed application updates are
  LightSpot features. ESPHome devices use their own YAML and update tools.

## Documentation layout

| Group | Files |
|-------|-------|
| Channel core | `item.h`, `itemCmd.h`, `abstractch.h`, `abstractin.h`, `abstractout.h`, `colorchannel.h`, `bright.h` |
| Inputs | `inputs.h` (+ rotary encoder), `modules/in_ccs811_hdc1080.h` |
| Config / main | `config.h`, `main.h`, `options.h`, `systemconfigdata.h`, `textconst.h` |
| Buses | `candriver.h`, `ipmodbus.h`, `owTerm.h`, `dmx.h` |
| Drivers | `modules/out_*.h` (one class per `CH_*` type) |
| CAN and Studio | `canevents.h`, `canhttp.h`, `cannode.h`, `protocol/can_node.h` |
| LightSpot application and transfer | `lightspot_app.h`, `lightspot_abi.h`, `protocol/can_ota.h`, `protocol/can_upload.h` |
| ESPHome and shared codec | `esphome/components/lighthub/lighthub.h`, `lighthub_protocol.h` |

## Build the reference

Run `python3 doxygen-docs/build.py` from a clean LightHub checkout with
Doxygen 1.18. Open `doxygen-docs/html/index.html` and check `doxygen-docs/doxygen-warnings.log`.
