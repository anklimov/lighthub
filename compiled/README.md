# LightHub v5.1.0 — выбор прошивки

[English](README.en.md) · **Русский** · [Документация](../documentation/README.md)

Ревизия исходников `3ad2343_2027-01-01` (поле `fw`). Сборки используют штатные [флаги](../build-flags/) без `custom-build-flags`. В выпуске **18 целей PlatformIO**: 15 обычных и 3 приложения со смещением для LightSpot Boot. Для CAN проверьте `can_events`, `can_node` и `can_ota` установленного мастера в [HTTP API v1](../documentation/core/studio_api.md#наблюдение-can).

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

Наличие API для управления **не означает** поддержку перепрошивки из Studio. Для [обновления сетевого контроллера через Studio](../documentation/core/ota.md) подходит только `.bin` приложения для Due, ESP32 или ESP32-C3. ESP-образы не включают загрузчик и таблицу разделов. Для первичной установки ESP используйте PlatformIO с соответствующей целью. Для Mega при прошивке по USB используйте `.hex`.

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

Для CAN OTA нужны **два разных файла**. [Загрузчик](lightspot-boot/v1.0.0/) устанавливается по UART/SWD, подписанное приложение `.lhfw` — через мастер из Studio. Обычный `stm32-noip/firmware.bin` из таблицы выше не содержит LightSpot Boot и не подходит для обновления по CAN.

| Плата | CAN RX/TX | [Загрузчик](../documentation/integrations/lightspot_boot_flashing.md) | [Приложение `.lhfw`](../documentation/integrations/can_ota.md#сборка-и-проверка) |
|---|---|---|---|
| OLIMEXINO-STM32, 128 КиБ | PB8/PB9 | [boot-f103-olmexino.bin](lightspot-boot/v1.0.0/boot-f103-olmexino.bin) | [light.lhfw](stm32-noip-canota-light/firmware.lhfw), BIN 97 812 из 107 520 байт |
| STM32F103 high-density, 512 КиБ | PA11/PA12 | [boot-f103-default.bin](lightspot-boot/v1.0.0/boot-f103-default.bin) | [full.lhfw](stm32-noip-canota-full/firmware.lhfw), BIN 163 244 из 490 496 байт |

`boot-release.pub` проверяет подписи выпуска загрузчика. В Studio загрузите [firmware.pub](lightspot-boot/v1.0.0/firmware.pub) для проверки приложения и свой `operator.pem` для авторизации сеанса. Если LightSpot Boot уже установлен, повторно прошивать его не нужно.

**Только для упаковки:** [базовый BIN, PA11/PA12](stm32-noip-canota/firmware.bin), [light BIN, PB8/PB9](stm32-noip-canota-light/firmware.bin), [full BIN, PA11/PA12](stm32-noip-canota-full/firmware.bin). Адрес приложения `0x08003400`. Эти файлы не предназначены для прямой прошивки или загрузки в Studio.

## Проверка файлов

В каталоге `compiled/` выполните `shasum -a 256 -c SHA256SUMS` (Linux: `sha256sum -c SHA256SUMS`). [Контрольные суммы](SHA256SUMS) охватывают 20 BIN/HEX и 2 LHFW. Для файлов из GitHub Releases используйте `SHA256SUMS` из того же выпуска: имена там содержат версию и плату. У загрузчика [отдельный подписанный список](lightspot-boot/v1.0.0/SHA256SUMS).

Для подготовки релиза соберите все 18 целей в чистой копии без `custom-build-flags/`. Издатель размещает проверенные `firmware.lhfw` рядом с `firmware.bin` в каталогах сборки `stm32-noip-canota-light` и `stm32-noip-canota-full`. Из корня проекта вызовите `python3 compiled/firmware.py update`, затем `python3 compiled/firmware.py check`. Для сборки в другом каталоге передайте обеим командам `--build-dir /путь/к/.pio/build`. Команда `check` сверяет пакеты с образами, а подпись проверяет Studio.
