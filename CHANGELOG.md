# Changelog

All notable releases of the LightHub firmware.
Detailed release notes are published on [GitHub Releases](https://github.com/anklimov/lighthub/releases).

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
