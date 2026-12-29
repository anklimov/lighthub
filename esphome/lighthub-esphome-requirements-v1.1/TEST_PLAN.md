# Test plan

[Панель ESPHome + LVGL по CAN, PT01–PT08](tests/PANEL_TESTS.md) — самостоятельный
стенд CAN-only. Его можно проводить до реализации радио.

## 29.12.2026 · этап 1

Локальная сборка ESPHome 2026.12.2, ESP-IDF 6.1.1. Пути от `esphome/`.
Размеры в байтах по отчёту сборщика, без учёта динамической памяти LVGL.

| Профиль | Сборка | Flash | Статическая RAM |
|---|---|---:|---:|
| `lighthub-panel.yaml` · Waveshare 4.3B-BOX | PASS | 473024 | 61348 |
| `tests/panel-can.yaml` · SPI | PASS | 417292 | 55880 |
| `tests/can-only.yaml` · все платформы | PASS | 311862 | 27043 |
| `lighthub-can.yaml` · Native API, тестовые secrets | PASS | 750778 | 47967 |
| `tests/packet-peer.yaml` · изолированный [стенд PI](PACKET_INTERFACE_PROFILE.md) | PASS | 697675 | 101827 |

[Команды проверок](../components/lighthub/README.md). C++11 и Python:
векторы CAN 1.1 PASS. C++17 `tests/test_gateway.cpp`, AddressSanitizer и
UndefinedBehaviorSanitizer: PASS. Имитированы кадры и часы, включая переход
через ноль, нагрузку очереди, таймауты, смену режима, конфликт, перезапуск,
отказ TX и bus-off. Для реального контроллера и HA требуются отдельные
измерения. На ESP32 DevKit учесть GPIO5 (strapping); `esp32_can` в этой
версии ESPHome использует устаревающий драйвер TWAI ESP-IDF.

## План интеграции

Аудит исходников, трассы по типам кадров, нагрузка CAN, регрессия старых
узлов, загрузка конфигурации и CAN OTA; затем [радиостенд](PACKET_INTERFACE_PROFILE.md)
и [матрица маршрутов](tests/ROUTING_TESTS.md). В отчёте: версии, флаги,
оборудование, логи, ожидаемый и фактический результат, PASS/FAIL/N/A.


## v1.1 extension
Synthetic candidate vectors run with Python standard library: `python tests/reference_codec.py`. They prove only reference encoder/decoder behavior, not firmware compatibility. Real captures and pinned peer wire fixtures are mandatory. Add negative authorization tests, repeated identical non-idempotent commands, two simultaneous lookup requests, response CRC preservation, overlapping config sequences, stale correlation, malformed RTR, wrong boot counters, HA entity freshness and bus-off recovery. Run prolonged loss/queue/config stream concurrency with watchdog and latency logs. Acceptance criteria include no false command success; no automatic replay of uncertain non-idempotent operations; no incomplete config apply; all old CAN firmware unaffected. Reference target ESP32 proposed; secondary targets subject to actual API/support. Define numeric latency/memory/queue budgets from baseline measurement before freeze.
