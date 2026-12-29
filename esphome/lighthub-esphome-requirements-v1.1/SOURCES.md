# Evidence and sources

## 2026-12-29 · концепция 1.2

- LightHub: база `019b56ef44e496b0509a885920a6ba2ab86ad3f6` и рабочие изменения
  в [кодеке](../components/lighthub/lighthub_protocol.h), `candriver.cpp`, `main.cpp`.
  Для повторной сборки нужен именно текущий заголовок с `LookupInfo`, `FreeHeap` и `CAP_OTA_BOOT`.
- Studio 1.5.0, `homeassistant-lighthub` `1e86b4b`: `can.py`, `channels.py`,
  `controller.py`, `broker.py`, `can_ota.py`. Экспорт ESPHome — план развития.
- ESPHome 2026.12.2: компоненты `canbus`, `esp32_can`, `mipi_rgb`, `ch422g`,
  `packet_interface`. [Проверки](TEST_PLAN.md).
- [Документация и схема Waveshare 4.3B](https://docs.waveshare.com/ESP32-S3-Touch-LCD-4.3B),
  [модификация BOX](https://www.waveshare.com/esp32-s3-touch-lcd-4.3b.htm?sku=28141).

## Original review — 2026-12-24
Source snapshots viewed on public master; exact SHA not captured, not a reproducible source freeze. Source observations in PROTOCOL and REVIEW must be verified by Stage 0 against deployed firmware.

- https://github.com/anklimov/lighthub/blob/master/lighthub/candriver.h — canid_t layout, subjId, enum values, API.
- https://github.com/anklimov/lighthub/blob/master/lighthub/candriver.cpp — sendStatus(), sendRemoteID(), Poll(), processPacket(), stream/config paths.
- https://github.com/anklimov/lighthub/blob/master/documentation/integrations/can_lightspot.md — CAN 50 kbps, address semantics, datagram description and documented lookup discrepancy.
- https://esphome.io/components/packet_interface/ — layer order, XXTEA, rolling code, reliability, session.
- https://esphome.io/components/packet_interface/espnow/ — unicast peer_address behavior and common channel requirement.
- https://next.esphome.io/blog/2026/12/16/packet-interface/ — layered design, distinction from entity/packet transport.

No hardware captures, compiler tests, exact commit hashes or actual Packet Interface byte vectors provided in this review. A failed raw file URL lookup was resolved by reading the repository's actual candriver filenames. Candidate radio framing is authored design, not existing LightHub or ESPHome protocol. Source documents are linked, not reproduced.
