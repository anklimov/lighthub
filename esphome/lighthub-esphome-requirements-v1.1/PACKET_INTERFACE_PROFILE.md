# Packet Interface profile — PROPOSED / feasibility gate

## Стенд ESPHome ↔ ESPHome · 1.2

[packet-peer.yaml](../tests/packet-peer.yaml) — отдельная прошивка для двух
ESP32-S3. Проверяет только upstream Packet Interface. Нет CAN, управления
нагрузкой, Wi-Fi AP, `lighthub` или согласованного формата радиокадра.
Сборка проверена на ESPHome 2026.12.2, двусторонний обмен ещё предстоит проверить.

## Профиль LightHub над PI · лабораторный стенд

`components/lighthub/lighthub_frame.h` кодирует кандидатный конверт v1
(`LH`, версия 1, флаг RTR, ID LE, DLC, hop, данные) и сверен с
`tests/reference_codec.py`. `components/lighthub/radio.cpp` использует
`packet_interface` без собственной криптографии/надёжности:

- `tests/radio-only.yaml` — endpoint без CAN: один unicast-пир,
  `targets`/`subscriptions`, локальные item, `discovery_mac`, без AP.
- `tests/dual-gateway.yaml` — CAN + ESP-NOW, один мост, `lookup_mac` на
  шлюзе, публикация статуса пира в CAN (`publish_to_can`).
- `packages/pi-unicast.yaml` — общий unicast PI-стек с XXTEA, rolling
  code, HDLC и session; `packages/panel-radio-base.yaml` — Waveshare без
  CAN-драйвера; `tests/panel-rf.yaml` и `tests/panel-dual.yaml` — панель
  и панель-мост.

Контракт не заморожен: PI-стенд с двумя платами и матрица
[ROUTING_TESTS](tests/ROUTING_TESTS.md) ещё не пройдены. Ограничения
использования PI (общий буфер, session buffer swap) требуют проверки
на реальной паре до закрепления версии.

1. Определить фактические STA MAC плат A и B. Записать общий случайный ключ
   стенда в `esphome/tests/secrets.yaml` под именем `lighthub_bench_key`.
   Не включать этот файл в репозиторий. Приведённые MAC — примеры.
2. Собрать каждую сторону с MAC **другой** платы, прошить по USB:

   ```sh
   esphome -s node_name lh-pi-a -s peer_mac 02:00:00:00:00:12 compile esphome/tests/packet-peer.yaml
   esphome -s node_name lh-pi-b -s peer_mac 02:00:00:00:00:11 compile esphome/tests/packet-peer.yaml
   ```

3. В обоих журналах проверить `session up`, затем передачу `PI` + uint16LE
   каждые 5 с. Сравнить `tx seq` одной платы с `rx seq` другой. `queued`
   означает только приём в очередь. Записать потери и повторы в обе стороны.
4. Проверить выключение и возврат одной платы, другой канал, неверный ключ
   и неизвестный peer. При несовпадении настроек не должно быть принятых
   тестовых данных. После восстановления сверить границы сессий и порядок
   пакетов. Зафиксировать версии, логи и трассы до перехода к радиоклиенту.

`top()` даёт верхний слой PI. Полученный `PacketBuffer` ссылается на чужую
память: стенд копирует 4 байта в пределах callback. Слои и параметры
воспроизводятся из YAML, а не из описания радиоконверта ниже.

## Contract investigation

Target ESPHome 2026.12.2; resolve exact tag/commit and all upstream dependencies in Stage 0/1. Direct unicast per peer (`peer_address`), no addressing layer with this option. One espnow component, multiple packet interfaces. Use same Wi-Fi channel, stable station MAC selection, explicit peer list, max radio payload 250 until tested. No compression/fragmentation initially; one envelope per PI message. Enable XXTEA + rolling code, HDLC reliability and session, unique keys. Layer order dictated by upstream. See official docs in SOURCES.md. Record actual key derivation, encryption padding, replay state, session and HDLC state machine, byte layout, timeouts/queue constraints, reconnect behavior from pinned source; do not reproduce cryptography from prose.

Agent A consumes actual PI API using external component integration (schema/codegen and C++ callbacks). Agent B feasibility spike: evaluate reuse/port of upstream PI components under applicable licenses and target toolchain; isolate required dependencies (scheduler, preferences, random, clock, ESP-NOW). Alternative compatible implementation only after bit-exact reference vectors and explicit decision. Do not assume ESPHome can be linked unchanged into Arduino/PlatformIO firmware. Pin source license and attribution. If cross-stack feasibility fails, stop and raise architecture decision; raw ESP-NOW is not an implicit fallback.

Evidence: successful ESPHome↔ESPHome reference peer first; then differential test with minimal LightHub-compatible host/target peer, including known keys (test only), boot counters, retransmission, session reset, wrong key, malformed input, loss and restarts. Explicitly record whether PI accepts ownership or copies buffer, return semantics, and callbacks. No assumption that enqueue or MAC ACK is application execution. No new custom security/reliability layer.

## Proposed YAML for upstream layers only (validate against pinned release)
```yaml
espnow:
  auto_add_peer: false
packet_interface:
  - platform: espnow
    id: peer12_pi
    peer_address: 'AA:BB:CC:DD:EE:FF'
    encryption:
      key: !secret lighthub_peer_12_key
      rolling_code_enable: true
    reliability:
      type: hdlc
    session:
```
This is not a full device configuration. Confirm `reliability` and `session` schema, Wi-Fi channel configuration and packet size through actual config validation. LightHub component consumes `peer12_pi`, not a separate raw ESP-NOW receiver.
