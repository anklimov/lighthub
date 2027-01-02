# Changelog

All notable releases of the LightHub firmware.
Detailed release notes are published on [GitHub Releases](https://github.com/anklimov/lighthub/releases).

## v5.1.0 — CAN discovery, LightSpot OTA and firmware stability

- [CAN discovery](protocol/can_studio_v1.md): masters report lookup, uptime, free heap and item activity on `$can`. Studio can bind nodes and publish their channels through the master.
- [LightSpot](documentation/integrations/can_ota.md): persistent configuration in Flash, signed CAN application updates and recovery for 128 KiB and 512 KiB STM32F103 boards. The initial bootloader installation is separate.
- [ESPHome](esphome/README.md): typed items, discovery profile 2 and experimental ESP-NOW support. Studio 1.6 can export remote panel bindings.
- [Modbus diagnostics](documentation/integrations/modbus_setup.md#диагностика-mbus): transaction logs identify the device, register range, item and decoded error code.
- MBUS now reads both words of `i32`/`u32` and sign-extends `i8h`/`i8l`. Poll ranges, address overflow and recursive `map.def` lookups are checked. AVR retains 32-bit measurements and baud rates.
- PID input timeout is in seconds (default 600, zero disables it). Malformed items no longer stall polling. Driver setup errors report the item name.
- MQTT skips topics that do not fit instead of publishing or subscribing to a truncated name. CLI commands report failed writes of MAC, passwords and network settings.
- DMX input handles all 32 RGBW groups, Art-Net accepts channels through 512, and ESP32/ESP32-C3 have hardware PWM for single, RGB and RGBW outputs. Fixed AVR white-channel arithmetic and input timers.

**Upgrade:** Back up JSON and network settings first. Check PID timeouts and include both registers of each 32-bit MBUS value in the same poll range. Choose the [image for your board](compiled/README.md). For LightSpot Boot use a signed `.lhfw` via Studio, not a standalone STM32 BIN.

## v5.0.0 — LightHub Studio

**[LightHub Studio 1.0](https://github.com/anklimov/lighthub-studio)** is the recommended visual editor for LightHub. Open an existing installation as an interactive diagram, trace connections across rooms and edit the controller's logic in Home Assistant. [Multi-room ventilation example and quick start (RU)](documentation/integrations/lighthub_studio.md) · [Firmware selection and checksums](compiled/README.md)

### Controller management

- Discover controllers, edit a diagram and JSON side by side, save versions, verify deployments and publish selected channels to Home Assistant via MQTT Discovery.
- Authenticated `GET /api/v1/info` reports the board, firmware revision, build options, network settings, log levels and configuration state. MQTT publishes retained `$ip` and `$info`. [Protocol and bench checks](documentation/core/studio_api.md)
- Track saved (`saved_etag`) and running (`etag`) configuration revisions separately. Pull supports `host[:port][/base]`. UDP logging recovers after network restarts and slow sends.

**Upgrade:** Back up the configuration outside the controller before flashing. Choose the exact board variant. Connect in snapshot-only mode first. A local Push or restore **replaces the full file and disables automatic portal Pull**, even before `load`. No MQTT broker is required for editing or snapshots.

### Other changes since v4.5.2

- Sprinkler (CH 23): DRY mode now overrides ON; DRY mode survives restart (persisted in config);
  status topics published on controller start and on ON/OFF mode change
- Sprinkler: `FREEZE` takes precedence over `DISABLE` in `/ctrl` status
- Multivent (CH 18): finalized (released in production); zone-level `FREEZE`/`UNFREEZE`,
  `HIGH`/`MEDIUM`/`LOW` fan control, `boost`/`supress`/`overridecmd`/`turnbyfan` AC-node options
- Mercury (CH 22): `pollingInterval` widened to 32-bit (longer timer)
- CAN 1.1 queries and experimental [ESPHome gateway](esphome/README.md)
- Fix duplicate string `scmd`/`rcmd` execution, missing initial zero readings in MBUS, passive ventilation mode and repeated sprinkler reports while frozen. AC `quiet` retains its `queit` alias.
- Rotary encoder input (T:32) with profiles (`act`/`activate`)
- Build matrix: 15 PlatformIO targets including `stm32-noip`; nine include HTTP API v1.
- STM32 Ethernet: enable link-time optimization to fit 128 KiB flash. The stock `stm32` profile has no Modbus UART and excludes Mercury; use `due` or `lighthub21` for CH 22.
- Documentation: full audit against source code, restructured `documentation/` tree,
  in-repo port of the official wiki, EN Doxygen comments + developer site

## v4.5.2

Bug-fix release (see [release notes](https://github.com/anklimov/lighthub/releases)).

## v4.5.1

Bug-fix release (see [release notes](https://github.com/anklimov/lighthub/releases)).

## v4.5.0

See [release notes](https://github.com/anklimov/lighthub/releases).

## v4.4.0

- Full-featured CAN driver released — inter-controller communication and non-IP lightspot support

## v4.3.x and earlier

See [GitHub Releases](https://github.com/anklimov/lighthub/releases).
