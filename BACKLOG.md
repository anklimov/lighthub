# Backlog

Known issues and deferred items (code and docs). Format: `ID — item — context/status`.

## v5.1.0 stabilization

Source revision `3ad2343`. The owner confirmed testing on a LightHub controller.
All 18 stock environments built. Host checks used simulated I/O, not hardware
coverage of every board. See [release images](compiled/README.md).

| Audit IDs | Resolved in v5.1.0 | Verification |
|---|---|---|
| 1.01–1.09 | PID seconds and overflow, polling progress, thermostat guard, MAC parsing and persistence, MBUS resend width | PID rollover, malformed MAC and write failures |
| 1.11–1.32 | Bounded MQTT topics, templates, subscriptions, retained cleanup and flash strings | Exact fit, overflow, full packets and missing template keys |
| 2.01–2.11, 2.14–2.15 | MBUS word assembly, state initialization, address and buffer bounds, signed values, `map.def` depth, signed bytes and 32-bit baud | Register 65535, missing second word, signed bytes and cycles |
| 3.05, 3.08 | Named setup failures and safe PID diagnostics | Build and code review |
| 4.01–4.11, 4.13–4.14 | DMX allocation, indexing, interrupt handoff and 16-bit Art-Net bounds | Groups 0, 15, 16, 31 and channels 256–512 |
| 4.16–4.17, 4.19 | PWM initialization, ESP32 LEDC channel reuse, AVR white-channel arithmetic | Simulated LEDC duty and pin reuse; AVR build |
| 5.01–5.12, 5.14 | CLI passwords and write results, input timer, logging, command formatting, legacy Modbus result | Short writes, failed commit, short buffers and 32-bit extremes |

Deferred audit IDs: 1.10; 2.12–2.13, 2.16–2.24; 3.01–3.04, 3.06–3.07, 3.09;
4.12, 4.15, 4.18; 5.13.

## Code

- **CONFIG-BIN-RETIRE** — Migrate zeroconf-lighthub to authenticated
  `/api/v1/info` (including log levels, network settings and portal flags).
  Check other legacy clients and only then retire `/config.bin` over HTTP.
  Keep the LHC3 storage layout. Never expose passwords via info or MQTT.

- **PROVISION-AUTH** — Authenticate the provisioning server and the configuration
  for the intended device before applying it. Include replay protection, key
  rotation and recovery on memory-constrained targets. ETags are validators only.
- **OTA-AUTH** — Verify firmware origin, target and version before activation;
  cover interrupted updates and recovery. Review legacy file access, password
  transport and secret redaction on all logging paths.

- **AC-LEGACY** — Remove the legacy `queit` subitem alias for AC quiet mode
  (`out_ac.cpp`, `QUIET_LEGACY_P`). Fixed the typo to `quiet` in v5.0.0; drop the alias
  in the next major release.
- **RGB-DEAD** — The `/RGB` topic suffix is dead: `S_RGB` is not handled by the core
  (`item.cpp`) nor by color drivers (`colorchannel.cpp`); numeric strings in the common/`/set`
  topic are parsed as HSV. Either implement RGB input parsing or remove `/RGB` from the
  suffix table.
- **HEX-RRGGBB** — Home Remote `#RRGGBB` notation does not work: `getIntFromStr`
  (`utils.cpp`) silently skips hex characters, so `#FF0000` yields 0. Either implement
  hex parsing in `Ctrl()` or drop the notation from docs.
- **PID-CHAN-TYPE** — `out_pid::getChanType()` returns `CH_THERMO` (5) instead of `CH_PID` (13)
  (`out_pid.cpp`). Verify whether this is intentional (core treats PID as a thermostat for
  ON/OFF semantics) and document or fix.
- **CAN-SPI** — External SPI CAN controller support for chips without built-in CAN
  (Mega2560, ESP8266) — designed in the CAN draft doc, not implemented in `candriver.cpp`.
- **ROTARY-T99** — Rotary input `T:99` with profiles and `goto`/`onenter` handlers
  ("scenario" rotary encoder) — designed in the rotary draft doc, not implemented.
- **PWM-RGBWW** — Five-pin `CH_PWM` is recognized as RGBWW but `PixelCtrl`
  only drives single, RGB and RGBW outputs. Define white-channel mixing and
  verify it on hardware. DMX RGBWW is a separate driver.
- **SPILED-DMX-SUBITEM** — LED pixel addressing via subitem (10-20) works only for
  CH_SPILED; the DMX driver ignores subitem. Clarify or implement.

## Docs

- **DOC-EN** — Bilingualization: port RU docs to EN (GitHub Wiki / developer site).
  Baseline: `documentation/reference/dokuwiki-2026-10-02/` + audited RU docs.
- **DOC-WIKI** — Sync the lazyhome.ru dokuwiki with the repo (CAN 50 kbit/s, sprinkler DRY
  features, rotary encoder, new channel types).
- **DOC-SITE** — [Doxygen](https://anklimov.github.io/doxygen/) updated for 5.1.0.
  Optional: regenerate the reference in CI when firmware, CAN or ESPHome APIs change.

## Release v5.1.0 — remaining bench checks

- Verify LEDC output and reconfiguration on ESP32 and ESP32-C3, DMX/Art-Net
  boundary channels and MBUS signed/32-bit readings on representative devices.
- Repeat the [CAN OTA smoke test](documentation/integrations/can_ota.md)
  with both v5.1.0 packages, including return to `app` and `confirmed=true`.
