# Two ESP32s on CAN: a button and an LED

**English** · [Русский](README.md) · [Sequence diagrams](../README.en.md) · [YAML reference](../components/lighthub/README.md)

Board **A** owns the LED. A button on **B** controls it over CAN. An optional second button on A works locally. Flash both over USB and run them without a computer, LightHub controller, Studio, Wi-Fi, MQTT or `secrets.yaml`.

## Wiring

Use two classic ESP32 DevKits (`esp32dev`), two 3.3 V CAN transceivers such as SN65HVD230, a momentary button, an LED and a 330 Ω resistor. The [HA gateway](../lighthub-can.yaml) and [Waveshare panel](../lighthub-panel.yaml) have different pin assignments.

| Connection | A · [can-only.yaml](can-only.yaml) | B · [automations.yaml](automations.yaml) |
|---|---|---|
| ESP32 TX → transceiver TXD | GPIO22 | GPIO22 |
| ESP32 RX ← transceiver RXD | GPIO35 | GPIO35 |
| SN65HVD230 supply | 3V3 and GND | 3V3 and GND |
| Button between GPIO18 and GND | Optional local button | Remote button |
| LED | GPIO23 → 330 Ω → anode, cathode → GND | Watch the USB log |

Connect CANH to CANH, CANL to CANL and GND to GND. Use one 120 Ω terminator at each end, counting any resistors on the modules. Expect about 60 Ω across CANH and CANL with power off. Never connect CANH or CANL directly to GPIO.

## Flash and test

Keep the `esphome/examples/`, `esphome/components/lighthub/` and `esphome/packages/` layout. Both boards include the same [CAN settings](../packages/panel-can.yaml): 50 kbit/s and extended IDs. From the repository root with ESPHome 2026.12.2, substitute your USB ports:

```sh
esphome config esphome/examples/can-only.yaml
esphome config esphome/examples/automations.yaml
esphome run esphome/examples/can-only.yaml --device /dev/ttyUSB0
esphome run esphome/examples/automations.yaml --device /dev/ttyUSB1
```

Exit A's log with `Ctrl+C` or open a second terminal. Power both boards.

1. Wait for `21:1 observed OFF` or `ON` in B's log. B requests state two seconds after boot and every 45 seconds. You can also press the local button on A.
2. Press B's button. The LED on A should change. B logs the state **reported by A**. Releasing the button does not send another command.
3. Press A's local button. B should follow. You can also add a [panel](../lighthub-panel.yaml) with `remote_id: "21"` and `relay_id: "1"`.
4. `unavailable, press ignored` means B skipped the command and attempted a read. Check power, TX/RX, termination and addressing. Press again once state returns. The missed press is not replayed.

## How the binding works

On A, `local_items` binds `item_id: 1` to `switch_id: desk_led` under `controller_id: 21`. On B, `platform: lighthub` exposes the same `21:1` address as `remote_led`. B's own `controller_id: 0` means it does not advertise an address. `switch.toggle` chooses ON or OFF from the last observed state. Receiving a report never triggers another command.

**Add a sensor.** If A already has a Celsius sensor named `room_temp`, add `- {item_id: 8, sensor_id: room_temp, value_type: celsius}` to its `local_items`. Add this to B:

```yaml
sensor:
  - platform: lighthub
    id: room_temperature
    internal: true
    lighthub_id: lh_bus
    controller_id: 21
    item_id: 8
    suffix: val
    value_type: celsius
    unit_of_measurement: "°C"
    on_value:
      - logger.log:
          format: "21:8 = %.1f C"
          args: [x]
```

A publishes samples after filtering. Set `status_timeout` longer than the normal gap between samples. Refreshing the LED does not refresh the temperature.

## More examples

* [Native API gateway](../lighthub-can.yaml) · [Home Assistant setup](../README.en.md#4-home-assistant-without-mqtt)
* [Waveshare touchscreen](../lighthub-panel.yaml) · [ILI9341 + XPT2046](../tests/panel-can.yaml) · [Shared LVGL logic](../packages/panel-relay.yaml)
* [ESP32-S3 temperature and BOOT button](../packages/s3-can-bench.yaml) · [Address mapping](../components/lighthub/README.md#local-sensor-and-boot-bench)
* [RGB, setpoints and events](../components/lighthub/README.md#entity-mapping) · [Full compile fixture](../tests/can-only.yaml)

## ESP-NOW

The experimental **ESP32-S3 pair** uses [endpoint 32](espnow-only.yaml) and [gateway 31](dual-gateway.yaml). Keep `../tests/` and the [ESP-NOW package](../packages/pi-unicast.yaml). The gateway uses CAN RX/TX on GPIO4/GPIO5 through a transceiver. Use only one gateway per CAN segment.

1. Set each `peer_mac` to the **other** board's radio MAC. The logical `discovery_mac` is separate.
2. Set `lighthub_bench_key` in `esphome/examples/secrets.yaml` to a shared secret for this pair. Both radios use the same channel (6 in this example).
3. Run `esphome config` for both files, flash them and look for `Connected peer` and chip temperature readings.

This is a [radio test profile](../components/lighthub/README.md#radio-endpoint-and-single-dual-gateway). Two-board hardware operation and interoperability with a LightHub firmware radio peer have not been verified.
