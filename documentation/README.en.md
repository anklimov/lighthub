# LightHub documentation

**English** · [Русский](README.md) · [Project overview](../README.md) · [What's new in v5.1.0](../CHANGELOG.md#v510--can-discovery-lightspot-ota-and-firmware-stability)

## Get started

LightHub runs automation on the controller. [LightHub Studio](integrations/lighthub_studio.en.md) runs in Home Assistant and lets you edit the same project as a diagram or JSON. Try the button-to-light example without hardware, or read an existing board before changing it.

| What do you want to do? | Start here |
|---|---|
| Try Studio without a board | [Install Studio and edit a draft](integrations/lighthub_studio.en.md#try-it-without-hardware) |
| Flash a new controller | [Find the right image](../compiled/README.en.md) and [install it](hardware/flashing.en.md) |
| Connect an existing installation | [Import a read-only snapshot](integrations/lighthub_studio.en.md#connect-a-controller) and check the saved and running revisions |
| Add a sensor to Home Assistant | [Publish a channel with MQTT Discovery](integrations/lighthub_studio.en.md#publish-a-channel-to-home-assistant) |
| Add a LightSpot node | [Bind it to a CAN master](integrations/lighthub_studio.en.md#lightspot-and-can) or [install LightSpot Boot and its signed application](../compiled/lightspot-boot/README.en.md) |
| Connect ESPHome boards over CAN | [Try a button and LED without a master](../esphome/examples/README.en.md) or [export panel bindings from Studio](integrations/lighthub_studio.en.md#esphome) |

## How a project works

An **input** reports an event, such as a button click. A named **item** is a channel, such as a relay called `door`. An **action** links an event to a command on an item. For example, `click` → `TOGGLE` → `door` switches the relay each time the button is pressed. Changing `TOGGLE` to `ON` makes repeated clicks leave the light on.

Saving a version in Studio changes only the project. Sending it writes the complete JSON to **Flash**. Applying it loads the saved file into **RAM**. When troubleshooting, compare both revisions: a saved file may not be running yet. A controller that downloads configuration from a portal should be imported in snapshot mode to keep automatic downloads enabled.

## Reference library

The detailed references below are in Russian. The [example directory](examples/README.md) includes JSON files you can adapt to your board.

| Topic | Guides |
|---|---|
| Architecture | [Autonomous operation and Home Assistant](autonomous_home.md) · [Single and distributed installations](implementation_example.md) · [Core concepts](core/core_concepts.md) |
| Configuration | [JSON structure](core/light_hub_полное_инженерное_описание_json_конфигурации_v2.md) · [Loading and saving files](core/config_file_workflow.md) · [Examples by channel](core/configuration_examples.md) |
| Channels | [Channel types](core/channel_types_reference.md) · [Technical table](core/technical_channel_types_table.md) · [Driver parameters](core/modules_description.md) · [Driver examples](core/modules_real_config.md) |
| Inputs | [Button gestures](core/button_presses.md) · [Rotary encoders](core/rotary_encoder.md) · [Analog inputs and mapping](core/analog_inputs_and_map.md) |
| MQTT | [Quick reference](core/mqtt_quick_reference.md) · [Topics and commands](core/mqtt_api_reference.md) · [Suffixes](core/suffixes_reference.md) · [Command signatures](core/command_signature.md) |
| Controller access | [HTTP API v1](core/studio_api.md) · [Serial CLI](core/cli_interface.md) · [Web UI](core/web_ui.md) · [OTA](core/ota.md) |
| Buses | [CAN and LightSpot](integrations/can_lightspot.md) · [CAN OTA](integrations/can_ota.md) · [Studio protocol](../protocol/can_studio_v1.md) · [Modbus and diagnostics](integrations/modbus_setup.md) · [1-Wire](integrations/1wire_sensors.md) |
| Integrations | [Home Assistant](integrations/homeassistant.md) · [ESPHome (EN)](../esphome/README.en.md) · [openHAB](integrations/openhab.md) · [Remote access](integrations/work_remotely.md) |
| Modules | [Multi-zone ventilation](modules/multivent_module_description.md) · [Irrigation](modules/Sprinkler_module.md) · [Irrigation dashboard](modules/Sprinkler_HomeAssistant.md) |
| Hardware | [Platforms](hardware/hardware_platforms.md) · [Pin assignments](hardware/pins_io.md) · [MAC addresses](hardware/mac_address.md) |
| Archive | [Wiki snapshot](reference/dokuwiki-2026-10-02/README.md) · [Illustrations](reference/images/) |
