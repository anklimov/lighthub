# OTA — обновление прошивки по воздуху

## Обновление из LightHub Studio

**Сетевой контроллер LightHub.** Если на плате уже есть HTTP API v1, откройте [LightHub Studio](../integrations/lighthub_studio.md), сохраните снимок и выберите [образ своей платы](../../compiled/README.md). Через `/sketch` Studio передаёт только `.bin` приложения: Due — 16–256 КиБ, ESP32 и ESP32-C3 — 16 КиБ–3 МиБ. Загрузчик, полный образ Flash и `.hex` не подходят. После перезапуска проверьте `fw` и активную ревизию. Для первой установки см. [заливку прошивки](../hardware/flashing.md).

**LightSpot без IP.** После [первичной установки загрузчика](../integrations/lightspot_boot_flashing.md) выберите **Устройства CAN → Обслуживание CAN → Проверить узел**. Приложение передаётся [через мастер CAN](../integrations/can_ota.md) в подписанном файле `.lhfw`. Выберите [light или full](../../compiled/README.md#lightspot-can-ota) по плате, памяти и распиновке.

**Узел ESPHome (`target=2`).** Для сборки и обновления используйте ESPHome. [Экспорт YAML из Studio](../../esphome/README.md#привязки-панели-из-studio) предназначен для отдельной панели.

## ArduinoOTA без Studio

Контроллер имеет возможность обновлять свою прошивку "по воздуху" через http [API](https://www.lazyhome.ru/dokuwiki/doku.php?id=api)
Данная возможность доступна для следующих вариантов прошивки:
  * due
  * lighthub21
  * esp32-wifi
  * esp32c3-wifi
  * esp8266-wifi
  * mega2560-optiboot
  * m5stack

Прошивка должна быть скомпилирована с опцией OTA (предкомпилированные версии прошивок для указанных выше окружений уже скомпилированы с такой опцией)

## Управление размером/опциями прошивки

Образ должен помещаться в область для обновления. На Mega2560 это не более половины flash, поэтому для OTA используют компактную сборку и соответствующий загрузчик. На ESP32 размер слота задаёт таблица разделов.

См файл build-flags/build\_flags\_mega2560-optiboot с опциями по умолчанию, которые можно переопределить в  custom-build-flags/build\_flags\_mega2560-optiboot

Подробнее про опции компиляции в разделе [опции компиляции](https://www.lazyhome.ru/dokuwiki/doku.php?id=опции_компиляции)

## OptiBoot

Для того, чтобы Mega2560 имела возможность обновлять сама себе прошивку, необходимо заменить ее штатный кривой бутлоадер на optiboot. Кроме всего прочего, этот загрузчик занимает намного меньше места, чем штатный. Поэтому, если вы зачем-то до сих пор используете Mega - загрузчик лучше обновить (тем более, что у старых штатных загрузчиков не работает watchdog)

Проект Optiboot живет здесь: https://github.com/Optiboot/optiboot

Конкретно вариант для Mega2560 тут: https://github.com/MCUdude/MegaCore

Инструкция для загрузки там имеется. Шить проще всего "штатным"  Arduino IDE, используя любую другую AVR Arduino в качестве программатора.

Как ее приспособить для этого, описано тут https://docs.arduino.cc/built-in-examples/arduino-isp/ArduinoISP/

## Где что лежит

Компилированные образы прошивок доступны в папке compiled
Там же размещены примеры скриптов, прошивающих образ (как по кабелю так и OTA)

Тулзы для этого выложены в папке compiled/tools

Пример прошивки по воздуху:

```
arduinoOTA -address 192.168.1.2 -port 80 -username arduino -password password -sketch firmware.bin -b -upload /sketch
```

В примере приведены username и password по-умолчанию
Пароль необходимо сменить на свой

Задать пароль и сохранить его в NVRAM можно при помощи команды otapwd [cli\_интерфейс](cli_interface.md)

для коммита прошивки от 20/05/24 и позднее, можно воспользоваться опциями компиляции DEFAULT\_OTA\_USERNAME и DEFAULT\_OTA\_PASSWORD

Примечание (2026-10-02): OTA в актуальных версиях прошивки переделана. Механизм управляется опцией компиляции `OTA_ENABLE` (флаг в `build-flags/build_flags_*` и код под `#ifdef OTA_ENABLE` в `lighthub/main.cpp`), обновление по воздуху для ESP-платформ осуществляется через библиотеку ArduinoOTA (форк https://github.com/anklimov/ArduinoOTA). Для ESP32/ESP8266 в `platformio.ini` задана таблица разделов `board_build.partitions = min_spiffs.csv`, выделенная под обновление прошивка больше не ограничена правилом «строго не более 50% flash» (комментарий в platformio.ini: «>50% space - ok for ESP due spare partition»). Правило 50% flash по-прежнему актуально для AVR-платформ (MEGA2560). Порт OTA по умолчанию 65280 (`OTA_PORT`, `lighthub/options.h:28-29`), для esp32-wifi задан `-DOTA_PORT=80`. В wiki не упомянута сборка esp32c3-wifi, также поддерживающая OTA.

## Сверка с кодом (2026-10-02)

- Корректно: опция `OTA_ENABLE` присутствует в build-flags для due, lighthub21, esp32-wifi, esp8266-wifi, mega2560, mega2560-optiboot, mega2560slim, m5stack и esp32c3-wifi.
- Корректно: `DEFAULT_OTA_USERNAME`/`DEFAULT_OTA_PASSWORD` (по умолчанию `arduino`/`password`) — `lighthub/options.h:394-399`; команда `otapwd` сохраняется пароль в NVRAM — `cmdFunctionOTAPwd` (main.cpp:1761), `systemConfig::setOTAPwd` (config.cpp:107).
- Устарело: утверждение об обязательном ограничении «не более 50% flash» для всех архитектур — для ESP32/ESP8266 теперь используется отдельный раздел flash (`min_spiffs.csv` в `platformio.ini`, строки 142, 205, 282).
- Уточнение: пример с утилитой `arduinoOTA` соответствует `upload_command` из `platformio.ini` (строки 133, 212) — утилита по-прежнему используется в скриптах прошивки.
