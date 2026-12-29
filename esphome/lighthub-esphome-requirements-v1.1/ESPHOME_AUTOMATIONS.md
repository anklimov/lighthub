# ESPHome automation contract · концепция 1.2

## Локальный интерфейс

Для [сенсорной панели](LOCAL_PANEL.md) источником действия служит событие
пользователя LVGL, а источником индикации — наблюдаемое состояние сущности
`lighthub`. Обе части работают при `internal: true` без Native API. Отделять
касание от программного обновления виджета. Проверять актуальность и разрешение
команды в автоматизации, даже если на экране кнопка уже заблокирована.
См. [общий сценарий реле](../packages/panel-relay.yaml) и [PT01–PT08](tests/PANEL_TESTS.md).

В этапе 1 реализованы [условия, события и действия](../components/lighthub/README.md)
над CAN. `on_item_status` передаёт проверенный статус, `on_item_stale` относится
к конкретной сущности. `on_command_failed` синхронно сообщает о локальном
отказе; отсутствие ответа обрабатывает сценарий. Произвольные пакеты,
`send_raw` и радиосессии в текущий API не входят. RGB `light` реализован для
наблюдения и разовой команды по `ST_RGB`; неподтверждённый цвет не становится
текущим подтверждённым. `local_items` добавляет статический локальный RGB item:
адресная команда `status=0` от мастера обновляет локальный ESPHome `LightState`
и возвращает `ON`/`OFF` с `ST_HSV255` для MQTT-топиков `/cmd` и `/set`.
Входящие `ST_HS` и яркость `/set` меняются независимо. Broadcast, lookup и загрузка конфигурации в
локальном item не включены; RGBW white остаётся вне области.

`local_items` с `sensor_id` передаёт конечные значения локального сенсора
после фильтров как статус `S_VAL` (`ST_FLOAT`, `ST_FLOAT_CELSIUS` или
`ST_FLOAT_FARENHEIT`). `binary_sensor_id`, `switch_id` и `number_id` дают
статический локальный ON/OFF или числовой item с адресной командой и
ответом на `itemQuery`; `on_command` принимает команды в automation, а
`lighthub.report_status` публикует проверенный статус зарегистрированного
item. `local_items` поддерживает `rgbw: true` для светильников с белым
каналом (`ST_RGBW`, байт w — старший).

Типизированные хуки: `on_discovery` (запрос/ответ lookupMAC),
`on_metric` (`UpTime`/`FreeHeap`), `on_capabilities`,
`on_radio_connected`/`on_radio_disconnected`. Сессия радио сбрасывает
актуальность item и устройства; повторные команды не подавляются.
Пример передачи температуры через мастер и автономного `TOGGLE` с GPIO0:
[стенд ESP32-S3](../packages/s3-can-bench.yaml). Радиопрофиль и ограничения:
[PACKET_INTERFACE_PROFILE.md](PACKET_INTERFACE_PROFILE.md), [ROUTING.md](ROUTING.md).

## Общий контракт

Explicit YAML entities only. Switch (binary control), sensor (numeric), binary_sensor (reported bool), button (momentary), number (bounded writable value); text_sensor for text only if supported, light/select conditional on verified codec. Mapping by device/item/subitem/suffix and explicit value representation, units/range. No arbitrary numeric-to-command coercion. Decode status separately from command. Local state is observed state by default, not optimistic; pending desired state and timeout separate. Do not publish OFF on lost peer. Track transport session, device last-seen and per-item freshness independently. HA native API may not expose per-entity unavailable for every platform: Agent A must demonstrate behavior on pinned version; use dedicated device_online binary_sensor and item_valid/freshness entities if needed, document UI limitation instead of faking OFF. Numeric NaN where supported; no invalid boolean sentinel. On reconnect mark stale, request verified status if capability exists; otherwise await spontaneous report or explicit verified query; do not invent RTR support. Rate-limit refresh bursts.

Actions `lighthub.send_command`, `request_status`, `set_value`, `send_raw` (opt-in); templatable, validate at compile and runtime, use same route/authorization path. Status request returns unsupported if no verified mechanism. Triggers `on_device_online`, `on_device_offline`, `on_packet_received`, `on_command_failed`; conditions `device_online`, `route_available`, `item_available`. Callbacks only in component loop, owned payload, no reentrant transport call. Distinguish rejected/queued/transport confirmed if observable/observed status/timeout/unknown; correlation to application response only when protocol supports it. Stable entity IDs, no HA dependency for local automation. Test native API availability explicitly.
