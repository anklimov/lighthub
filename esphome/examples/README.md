# Две ESP32 на CAN: кнопка и светодиод

[English](README.en.md) · **Русский** · [Схемы обмена](../README.md) · [Справочник YAML](../components/lighthub/README.md)

Соберите два устройства ESPHome. Плата **A** управляет светодиодом, плата **B** переключает его кнопкой. Вторая кнопка на A работает локально. Обе платы можно прошить по USB, а затем запитать без компьютера. LightHub, Studio, Wi-Fi, MQTT и `secrets.yaml` для этой пары не требуются.

## Подключение

Нужны две классические ESP32 DevKit (`esp32dev`), два CAN-трансивера с логикой 3,3 В (например, SN65HVD230), кнопка без фиксации, светодиод и резистор 330 Ом. Это отдельный стенд: у [шлюза для HA](../lighthub-can.yaml) и [панели Waveshare](../lighthub-panel.yaml) другие выводы.

| Подключение | A · [can-only.yaml](can-only.yaml) | B · [automations.yaml](automations.yaml) |
|---|---|---|
| ESP32 TX → TXD трансивера | GPIO22 | GPIO22 |
| ESP32 RX ← RXD трансивера | GPIO35 | GPIO35 |
| Питание SN65HVD230 | 3V3 и GND | 3V3 и GND |
| Кнопка между GPIO18 и GND | Необязательная местная | Основная |
| Светодиод | GPIO23 → 330 Ом → анод, катод → GND | Смотрите журнал USB |

Соедините CANH с CANH, CANL с CANL и GND с GND. По одному терминатору 120 Ом на каждом конце линии, с учётом уже установленных на модулях. При выключенном питании между CANH и CANL должно быть около 60 Ом. Не подключайте CANH/CANL к GPIO напрямую.

## Прошивка и проверка

Сохраните структуру `esphome/examples/`, `esphome/components/lighthub/` и `esphome/packages/`. Оба файла используют [общие настройки CAN](../packages/panel-can.yaml): 50 кбит/с и расширенные идентификаторы. Из корня репозитория выполните команды для ESPHome 2026.12.2, заменив имена портов на свои:

```sh
esphome config esphome/examples/can-only.yaml
esphome config esphome/examples/automations.yaml
esphome run esphome/examples/can-only.yaml --device /dev/ttyUSB0
esphome run esphome/examples/automations.yaml --device /dev/ttyUSB1
```

После первой прошивки выйдите из журнала A с помощью `Ctrl+C` или откройте второй терминал. Включите обе платы.

1. Дождитесь в журнале B `21:1 observed OFF` или `ON`. Через две секунды после старта B запрашивает состояние, затем повторяет чтение каждые 45 секунд. Можно также нажать местную кнопку A.
2. Нажмите кнопку B. Светодиод на A должен переключиться. В журнале B появится **полученный от A** статус. Отпускание кнопки не посылает второй команды.
3. Нажмите местную кнопку A. В журнале B состояние тоже изменится. Так к этому же каналу можно добавить [панель](../docs/LOCAL_PANEL.md) с `remote_id: "21"` и `relay_id: "1"`.
4. Если видите `unavailable, press ignored`, B пропустила команду и запросила состояние. Проверьте питание обеих плат, RX/TX, терминаторы и адрес. После восстановления нажмите снова: пропущенное нажатие не воспроизводится.

## Что связывает две платы

На A номер канала относится к локальному выходу. Фрагмент из `lighthub`:

```yaml
controller_id: 21
local_items:
  - item_id: 1
    switch_id: desk_led
```

На B этот канал выглядит как обычный переключатель:

```yaml
switch:
  - platform: lighthub
    id: remote_led
    internal: true
    lighthub_id: lh_bus
    controller_id: 21
    item_id: 1
    require_fresh_status: true
```

У самой B в `lighthub` стоит `controller_id: 0`: она не объявляет себя владельцем каналов. `21` внутри `switch` — адрес **удалённой** A. `switch.toggle` на B выбирает `ON` или `OFF` по последнему состоянию; обратный статус обновляет `remote_led`, не вызывая повторной команды.

**Как добавить датчик.** Если на A уже есть сенсор `room_temp` в °C, добавьте в `local_items` строку `- {item_id: 8, sensor_id: room_temp, value_type: celsius}`. На B добавьте:

```yaml
sensor:
  - platform: lighthub
    id: room_temperature
    internal: true
    lighthub_id: lh_bus
    controller_id: 21
    item_id: 8
    suffix: val
    value_type: celsius
    unit_of_measurement: "°C"
    on_value:
      - logger.log:
          format: "21:8 = %.1f C"
          args: [x]
```

Показания передаются после фильтров сенсора. Выберите `status_timeout` больше обычного интервала между показаниями. Опрос реле не обновляет температуру.

## Другие примеры

| Задача | Файлы |
|---|---|
| Наблюдение и управление из Home Assistant | [Шлюз Native API](../lighthub-can.yaml) · [Инструкция](../README.md#шлюз-в-home-assistant) |
| Экран без сети | [Waveshare](../lighthub-panel.yaml) · [ILI9341 + XPT2046](../tests/panel-can.yaml) · [Логика LVGL](../packages/panel-relay.yaml) |
| Датчик и команда с кнопки BOOT | [Пакет ESP32-S3](../packages/s3-can-bench.yaml) · [Настройка адресов](../components/lighthub/README.md#local-sensor-and-boot-bench) |
| RGB, уставки и события | [Справочник](../components/lighthub/README.md#entity-mapping) · [Конфигурация для проверки сборки](../tests/can-only.yaml) |

## ESP-NOW

Экспериментальная пара для **двух ESP32-S3**: [радиоузел 32](espnow-only.yaml) и [шлюз 31](dual-gateway.yaml) используют готовые конфигурации из `../tests/` и [пакет ESP-NOW](../packages/pi-unicast.yaml). Сохраните эти каталоги. У шлюза CAN RX/TX — GPIO4/GPIO5 через трансивер. На одном сегменте допускается один такой шлюз.

1. В `peer_mac` каждого файла укажите MAC-адрес радио **другой** платы. Логический `discovery_mac` узла — отдельный идентификатор.
2. Поместите общий секрет этой пары `lighthub_bench_key` в `esphome/examples/secrets.yaml`. Обе платы должны работать на одном радиоканале (в примере 6).
3. Проверьте оба файла командой `esphome config`, затем прошейте платы и проверьте сообщения `Connected peer` и показания температуры кристалла в журнале.

Это стенд для проверки [радиопрофиля](../components/lighthub/README.md#radio-endpoint-and-single-dual-gateway). Совместимость с радиоустройством на прошивке LightHub и работа пары на реальном оборудовании пока не подтверждены.
