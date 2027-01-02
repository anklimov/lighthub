# LightHub

[English](README.md) · **Русский**

LightHub — контроллер домашней автоматики с открытой схемой и исходным кодом. Он управляет светом, отоплением, вентиляцией и поливом на месте, даже когда сервер Home Assistant выключен. Можно использовать плату LightHub или совместимую Arduino Mega, Due, ESP8266, ESP32, ESP32-C3, STM32, nRF52840 или M5Stack.

[С чего начать](documentation/README.md) · [Выбор прошивки](compiled/README.md) · [Установка](documentation/hardware/flashing.md) · [Что нового в v5.1.0](CHANGELOG.md#v510-ru)

**[LightHub и Home Assistant: один дом, два ритма](documentation/autonomous_home.md)** — как связать голосовое управление, удалённый доступ и панели ESPHome с автономными контроллерами. На примерах сравниваем CAN, «Быстрый Modbus», Wiren Board и KNX.

## Начните с LightHub Studio

**[LightHub Studio](https://github.com/anklimov/lighthub-studio) — визуальный редактор для Home Assistant.** Создайте проект с нуля или откройте конфигурацию работающего контроллера в виде схемы. По стрелкам можно проследить, на какие устройства влияет датчик. Измените настройки и сохраните версию перед отправкой на плату.

**Как одна вентиляционная установка обслуживает три комнаты?** По показаниям датчиков CO₂ контроллер регулирует общую подачу воздуха и положение заслонки в каждой комнате. Выберите блок вентиляции, чтобы увидеть его связи и изменить настройки.

![LightHub Studio: датчики CO₂ в трёх комнатах, общая установка и отдельные заслонки](documentation/reference/images/studio-ventilation.png)

Схема и JSON — два представления одного проекта. Из Studio можно опубликовать каналы в Home Assistant через MQTT Discovery. После настройки логика работает на самом контроллере.

[Добавить репозиторий в Home Assistant](https://my.home-assistant.io/redirect/supervisor_add_addon_repository/?repository_url=https%3A%2F%2Fgithub.com%2Fanklimov%2Flighthub-studio) · [Быстрый старт в Studio](documentation/integrations/lighthub_studio.md)

* **Попробовать без платы:** выберите **Новый проект → Кнопка → свет → Создать черновик**. MQTT-брокер не нужен.
* **Контроллер уже работает?** Сохраните JSON вне платы до обновления. Нужна [прошивка с HTTP API v1](compiled/README.md). Сверьте MAC и выберите **Подключить → Только снимок → Проверить и импортировать**. Отправка проекта заменяет весь файл и отключает автозагрузку с портала.
* **Добавляете узел CAN?** [Привяжите LightSpot к мастеру](documentation/integrations/lighthub_studio.md#lightspot-и-шина-can), опубликуйте каналы или [обновите приложение по CAN](documentation/integrations/can_ota.md). На мастере проверьте `can_events`, `can_node` и `can_ota` — одного HTTP API v1 недостаточно.
* **Используете ESPHome?** [Соедините две ESP32 по CAN](esphome/README.md) без сервера и контроллера LightHub или добавьте сенсорную панель к работающему LightHub. Studio 1.6 [выгружает привязки для панели](esphome/README.md#привязки-панели-из-studio). Собирайте и прошивайте устройства в ESPHome.

## LightHub v5.1.0

* Обнаружение узлов CAN и [подписанные обновления LightSpot](compiled/README.md#lightspot-can-ota) для плат с 128 и 512 КиБ Flash.
* [Исправления прошивки](CHANGELOG.md#v510-ru): тайм-ауты ПИД, чтение Modbus, обработка длинных топиков MQTT, Art-Net до канала 512 и аппаратный ШИМ на ESP32 и ESP32-C3.
* [HTTP API v1](documentation/core/studio_api.md) показывает модель, возможности сборки, диагностику и отдельные ревизии сохранённой и работающей конфигураций. В MQTT доступны `$ip` и `$info`.

## Что можно подключить

У платы LightHub 16 цифровых входов с опторазвязкой, 16 цифровых/аналоговых линий с защитой от электростатических разрядов, восемь выходов с открытым коллектором (до 0,5 А/50 В), DMX IN/OUT, Modbus RTU и 1-Wire. Для связи с другими контроллерами и узлами LightSpot без IP используется [двухпроводная шина CAN](documentation/integrations/can_lightspot.md).

Кнопки и выключатели, аналоговые датчики, термометры 1-Wire, датчики влажности и CO₂, реле, светодиодные и DMX-диммеры, настенные панели и оборудование Modbus RTU. Одно устройство может управляться и местной кнопкой, и через MQTT из [Home Assistant](documentation/integrations/homeassistant.md), [openHAB](documentation/integrations/openhab.md), Node-RED или Home Remote.

![Подключение устройств и сервисов к LightHub](documentation/reference/images/LightHubAppDiagram.png)

* [Пример системы](documentation/implementation_example.md) — от одной платы до распределённой сети с CAN и резервированием брокеров.
* [Примеры JSON](documentation/examples/README.md) · [Команды MQTT](documentation/core/mqtt_quick_reference.md) · [Консоль](documentation/core/cli_interface.md)
* [Полив](documentation/modules/Sprinkler_module.md) · [Многозональная вентиляция](documentation/modules/multivent_module_description.md) · [Энкодер](documentation/core/rotary_encoder.md)

## Платы и сборка

* **LightHub 2.1+ и Arduino Due** — аппаратные DMX IN/OUT и Modbus. Для LightHub с W5500 на CS 53 выберите `lighthub21`, для Due с Ethernet Shield на CS 10 — `due`.
* **Arduino Mega** — Ethernet Wiznet, ограниченная ОЗУ. Для обновления по USB используйте HEX; для сборки `mega2560-optiboot` нужен Optiboot.
* **ESP8266, ESP32, ESP32-C3, M5Stack** — Wi-Fi. Для первой прошивки используйте PlatformIO. Возможности UART и CAN зависят от платы и сборки.
* **STM32** — Ethernet через Wiznet или ENC28J60, либо LightSpot на CAN без IP. Для nRF52840 DK и Controllino есть отдельные сборки.

[Платформы](documentation/hardware/hardware_platforms.md) · [Распиновка](documentation/hardware/pins_io.md) · [Окружения PlatformIO](platformio.ini) · [Флаги сборки](build-flags/) · [Описание флагов (EN)](README.md#custom-build-flags)

Для локальной сборки добавьте нужные определения `-D` в `custom-build-flags/build_flags_<окружение>`. Например, `-DSERIAL_BAUD=115200` задаёт скорость консоли. Сначала проверьте штатные флаги конкретной платы. [Как собрать и прошить](documentation/hardware/flashing.md#быстрый-старт).

## Ссылки

[Сайт проекта](https://www.lazyhome.ru/) · [Вики](https://www.lazyhome.ru/dokuwiki/doku.php?id=start) · [Документация разработчика](https://anklimov.github.io/doxygen/) · [Расширение браузера](https://github.com/anklimov/zeroconf-lighthub) · [Релизы](https://github.com/anklimov/lighthub/releases)
