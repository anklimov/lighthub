# LightHub v5.0.0 — выбор прошивки

Ревизия исходников `e8a3e19_2026-12-27` (поле `fw`). Сборки используют штатные [флаги](../build-flags/) без `custom-build-flags`. В таблице — все 15 целей PlatformIO. Только перечисленные образы входят в релиз; прочие файлы в `compiled/` могут относиться к предыдущим версиям.

**Сохраните рабочий JSON вне платы до обновления.** Для первого запуска см. [инструкцию по прошивке](../documentation/hardware/flashing.md). Для настройки рекомендуем [LightHub Studio](../documentation/integrations/lighthub_studio.md). После обновления проверьте MAC и `fw`, начните с **Только снимок**.

## С HTTP API v1 для Studio

| Цель | Образ | Как выбрать |
|---|---|---|
| `lighthub21` | [BIN](lighthub21/firmware.bin) | LightHub на Due с W5500, CS 53 (ревизии 2.1 и выше) |
| `due` | [BIN](due/firmware.bin) | Обычная Arduino Due с Ethernet Shield, CS 10 |
| `esp32-wifi` | [BIN](esp32-wifi/firmware.bin) | ESP32, Wi-Fi |
| `esp32c3-wifi` | [BIN](esp32c3-wifi/firmware.bin) | ESP32-C3, Wi-Fi |
| `m5stack` | [BIN](m5stack/firmware.bin) | M5Stack Core ESP32 |
| `esp8266-wifi` | [BIN](esp8266-wifi/firmware.bin) | D1 mini, 4 МБ |
| `mega2560` | [HEX](mega2560/firmware.hex) | Mega с Wiznet 5x00 |
| `mega2560slim` | [HEX](mega2560slim/firmware.hex) · [BIN](mega2560slim/firmware.bin) | Компактная Mega, без mDNS: укажите IP |
| `mega2560-optiboot` | [HEX](Mega2560-optiboot/firmware.hex) · [BIN](Mega2560-optiboot/firmware.bin) | Mega с Optiboot, без mDNS: укажите IP |

Наличие API для управления **не означает** поддержку перепрошивки из Studio. Для [OTA в Studio 1.0](../documentation/core/ota.md) подходит только `.bin` приложения для Due, ESP32 или ESP32-C3. ESP-образы не включают загрузчик и таблицу разделов. Для первичной установки ESP используйте PlatformIO с соответствующей целью. Для Mega при прошивке по USB используйте `.hex`.

## Без HTTP API v1

| Цель | Образ | Плата |
|---|---|---|
| `mega2560-5100` | [HEX](mega2560-5100/firmware.hex) | Mega с Wiznet 5100 |
| `controllino` | [HEX](controllino/firmware.hex) | Controllino |
| `nrf52840` | [HEX](nrf52840/firmware.hex) | nRF52840 DK |
| `stm32` | [BIN](stm32/firmware.bin) | STM32 с Wiznet |
| `stm32-enc2860` | [BIN](stm32-enc2860/firmware.bin) | STM32 с ENC28J60 |
| `stm32-noip` | [BIN](stm32-noip/firmware.bin) | LightSpot, CAN без IP |

## LightSpot CAN OTA

Подписанные бинарные артефакты независимого загрузчика STM32F103 (исходники не публикуются) и открытые ключи проверки находятся в [`lightspot-boot/v1.0.0/`](lightspot-boot/v1.0.0/). Инструкция: [первичная прошивка boot](../documentation/integrations/lightspot_boot_flashing.md) и [обновление приложения через CAN](../documentation/integrations/can_ota.md). Загрузчик подписан отдельным ключом `boot-release.pub`; подпись `.lhfw`, сгенерированного BIN и авторизация OTA используют `firmware.pem` и `operator.pem` и с этой подписью не совпадают.

## Проверка файлов

В каталоге `compiled/` выполните `shasum -a 256 -c SHA256SUMS` (Linux: `sha256sum -c SHA256SUMS`). [Контрольные суммы](SHA256SUMS) относятся к файлам с путями из таблиц.

Для подготовки релиза собирайте все 15 целей в чистой копии репозитория без `custom-build-flags/`. Из корня проекта вызовите `python3 compiled/firmware.py update`, затем `python3 compiled/firmware.py check`. Для сборки в другом каталоге передайте обеим командам `--build-dir /путь/к/.pio/build`.
