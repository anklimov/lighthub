# Пример реализации: распределённая автономная система умного дома

> Cookbook по мотивам реального внедрения LightHub в коттедже: несколько
> этажных контроллеров, инженерная автоматика бойлерной и щитовой, шина
> CAN, Home Assistant. Пример **обобщён** — это не копия конкретной
> конфигурации, а типовое изложение возможностей и паттернов. Все адреса
> и имена — вымышленные образцы (root-топик `home`, IP вида
> `192.168.1.x`); фрагменты конфигураций — из
> [examples/](examples/README.md).

---

## Содержание

1. [Уровень 1 — простой одиночный контроллер](#1-уровень-1--простой-одиночный-контроллер)
2. [Уровень 2 — многокомпонентный дом](#2-уровень-2--многокомпонентный-дом)
3. [Уровень 3 — распределённая отказоустойчивая система](#3-уровень-3--распределённая-отказоустойчивая-система)
4. [Cookbook: кейсы и примеры](#4-cookbook-кейсы-и-примеры)
5. [Чек-лист внедрения](#5-чек-лист-внедрения)
6. [Что даёт такая архитектура](#6-что-даёт-такая-архитектура)

---

## 1. Уровень 1 — простой одиночный контроллер

Один контроллер LightHub закрывает базовые задачи: свет, пару реле,
термостат, счётчик. Управление — локальными кнопками и MQTT (Home
Assistant, Node-RED, любой MQTT-клиент).

```json
{
  "mqtt": ["floor1", "192.168.1.2"],
  "topics": { "root": "home" },
  "dmx": [3, 30],
  "items": {
    "lamp_living": [0, 5],
    "led_living":  [1, 9],
    "lights_all":  [7, ["lamp_living", "led_living"]],
    "heater_tank": [5, 24, 33],
    "waterctr":    [20, 0]
  },
  "in": {
    "0": { "T": 0,
           "click":  { "item": "lamp_living", "icmd": "TOGGLE" },
           "rpcmd":  { "item": "lamp_living", "icmd": "%+4" } },
    "5": { "T": 4, "emit": "home/s_out/t_room", "item": "heater_tank" },
    "41":{ "item": "waterctr/set", "scmd": "%0.01", "rcmd": "" }
  }
}
```

Здесь всё из [базовых концепций](core/core_concepts.md): item-каналы,
группы, команды `TOGGLE`/`%±N`, термостат с DHT-датчиком, счётчик
импульсов воды. Готовые сэмплы уровня:

* [easy/relay_gpio_switch.json](examples/easy/relay_gpio_switch.json) — реле и кнопка;
* [easy/thermostat_onoff_relay.json](examples/easy/thermostat_onoff_relay.json) — термостат;
* [easy/group_lighting_scene.json](examples/easy/group_lighting_scene.json) — группы света и сцены;
* [easy/counters.json](examples/easy/counters.json) — счётчики воды/газа + Mercury;
* [easy/analog_buttons_4button_switch.json](examples/easy/analog_buttons_4button_switch.json) — 4-кнопочный слаботочный выключатель.

**Когда этого достаточно**: квартира, дача, одно помещение — вся логика
умещается в одном контроллере и не требует шины CAN.

---

## 2. Уровень 2 — многокомпонентный дом

Дому с индивидуальной вентиляцией, мультизональным кондиционированием,
отоплением и сигнализацией нужно несколько контроллеров: **этажные**
(свет, климат комнат, панели) и **инженерные** (бойлерная, щитовая).
Их связывают шина CAN и MQTT.

### 2.1 Архитектура

```mermaid
flowchart TB
    subgraph LAN["Локальная сеть 192.168.1.0/24"]
        BR["MQTT-брокер + Home Assistant<br/>192.168.1.2"]
    end

    subgraph CANBUS["Шина CAN (2 провода)"]
        CAN((CAN))
    end

    subgraph FLOORS["Этажные контроллеры"]
        F1["floor1 — CAN 11<br/>свет 1 эт., радиаторы,<br/>замок двери, датчики"]
        F2["floor2 — CAN 12<br/>свет 2 эт., климат-панель,<br/>датчики, задвижки"]
    end

    subgraph TECH["Инженерные контроллеры"]
        T1["tech — CAN 15<br/>бойлерная: вентиляция,<br/>увлажнение, полив,<br/>счётчики, антиобледенение"]
    end

    F1 --- BR
    F2 --- BR
    T1 --- BR
    F1 --- CAN
    F2 --- CAN
    T1 --- CAN
```

| Роль | Контроллер | Что на нём живёт |
|---|---|---|
| Этаж | `floor1`, `floor2` | DMX-свет, радиаторные/напольные PID, панели Z031, датчики 1-Wire, протечки, кнопки |
| Инженерный | `tech` | Вентустановка (Modbus), увлажнитель, полив, счётчики, антиобледенение |

Принцип: **датчик, регулятор и исполнительный механизм могут жить на
разных контроллерах** — значения и уставки перелетают по CAN за
миллисекунды, статусы публикуются в MQTT для HA.

### 2.2 Распределённый климат: датчик на одном узле, PID на другом

Температура зала измеряется датчиком на `floor2`, а PID термостата
живёт на `floor1` (рядом с его термоклапаном). Отправляющая сторона
(`floor2`, секция `ow`):

```json
"ow": {
  "2800000000000001": [
    { "emit": "t_hall" },
    { "can": [11, 6, "val"] },
    { "can": [14, 5, "val", 1] }
  ]
}
```

Принимающая сторона (`floor1`) — PID с CAN itemID 6, каскад уставки
уходит в зону мультизонального AC на `tech`:

```json
"tzal": [
  [13, 6],
  [
    [150, 5, 5, 60, 240, 128],
    { "item": "rflzal/set" },
    { "can": [14, 5, "set", 1] }
  ],
  21, 526
]
```

* `[13, 6]` — тип 13 (PID) + **CAN itemID 6**: значение приходит по CAN
  `[11, 6, "val"]`.
* Выход 0–255 → `rflzal/set` — медленный PWM термоклапана
  (период 1800 с; отрицательный пин = инверсия для нормально-открытого
  клапана: «PID 100 % = клапан открыт = греет»).
* **Каскад** (третий элемент) исполняется при изменении уставки: та же
  уставка пользователя дублируется в зону `vac/zal` кондиционера.

Полный сэмпл: [examples/complex/climate_distributed_pid_can.json](examples/complex/climate_distributed_pid_can.json).

### 2.3 Вентиляция по CO2 с настенных панелей и из HA

CO2-датчики (Sensair S8, Modbus) и PWM-задвижки зон — на этажных
контроллерах; вентустановка и PID по CO2 — на `tech`. Запрос воздуха
зоны (`/fan` 0–255) формирует PID или человек; MULTIVENT балансирует
зоны и командует установкой; положение задвижки уходит по CAN на
этажный PWM-выход (0–10 В).

```mermaid
sequenceDiagram
    autonumber
    participant S as CO2 S8 (floor2)
    participant CP as PID co2bedr (tech)
    participant V as MULTIVENT vents (tech)
    participant U as Вентустановка (Modbus)
    participant D as Задвижка agbedr (floor2, PWM)
    participant P as Панель Z031

    S->>CP: CO2, ppm (poll 11 c)
    CP->>V: vents/bedr/fan ← 0–255
    V->>U: баланс зон → режим/вентилятор/уставка
    V->>D: CAN [12,42,"set"] → положение 0–255
    V-->>P: статус вентилятора зоны (CAN)
    Note over CP: авторежим: ENABLE/DISABLE<br/>с панели (fanauto) или HA (пресет)
```

`ENABLE`/`DISABLE` на PID — это включение/выключение
**авторегулирования** (подробнее —
[core_concepts.md, раздел 1.4](core/core_concepts.md)). Сэмпл:
[examples/complex/co2_ventilation_multivent_zones.json](examples/complex/co2_ventilation_multivent_zones.json).

### 2.4 Увлажнение, кондиционирование, отопление

* **Центральный увлажнитель** (насос, промывка, датчик давления, клапаны
  зон): влажность измеряет панель в комнате, зонный PID живёт на
  `tech`, клапан — рядом с ним. Авария уходит broadcast'ом на все
  панели. Сэмпл:
  [examples/complex/central_humidifier_zone_pids.json](examples/complex/central_humidifier_zone_pids.json).
* **Мультизональный кондиционер**: центральный блок по Modbus,
  VAC-координатор с PID зон, моторные задвижки с обратной связью,
  уставки батарей каскадом дублируются в зоны. Сэмпл:
  [examples/complex/multizone_ac_vac_motor_dampers.json](examples/complex/multizone_ac_vac_motor_dampers.json).
* **Отопление**: радиаторы — PID + slow-PWM термоклапаны; тёплые полы —
  PID + реле; котёл — телеметрия через шлюз KM200 (HTTP→MQTТ).
  Сэмплы: [pid_heating_batteries](examples/complex/pid_heating_batteries.json),
  [heating_relayx_floor](examples/complex/heating_relayx_floor.json).

### 2.5 Антиобледенение кровли

Показательный пример **разграничения ответственности**: сама система
обогрева кровли автономна и выполнена на простом PLC (управляет и
вентиляционной установкой). PLC отслеживает уличную температуру
(датчик подключён к PLC) и осадки (датчик с подогревом, Modbus,
напрямую к PLC); при их сочетании в заданных границах он подаёт 220 В
на трёхфазную систему плавного пуска греющего кабеля. Контроллер
LightHub обеспечивает **мониторинг и управление** автономной системой
из Home Assistant: вкл/выкл контуров, граничные температуры термостата,
задержку продолжения работы после окончания осадков.

```mermaid
flowchart LR
    subgraph PLC["Автономный PLC (Modbus 222)"]
        LOGIC["Логика:<br/>уличная T в окне [heatlow..heathi]<br/>+ осадки"]
        SSR["Трёхфазный мягкий пуск<br/>(220 В)"]
    end
    T["Датчик уличной T<br/>(вход PLC)"] --> LOGIC
    R["Датчик осадков<br/>с подогревом (Modbus)"] --> LOGIC
    LOGIC --> SSR
    SSR --> CABLE["Греющий кабель<br/>контур 1 / контур 2"]
    subgraph LH["Контроллер LightHub"]
        MON["Мониторинг + управление<br/>(регистры heat1/2, heati/heatlow,<br/>snowtime, left1/2)"]
    end
    PLC <-->|"Modbus RS485"| MON
    HA["Home Assistant"] --> MON
```

Сэмпл с картой регистров:
[examples/complex/roof_anti_icing_plc_modbus.json](examples/complex/roof_anti_icing_plc_modbus.json).

### 2.6 Освещение и «свет по движению»

* DMX-диммеры и RGBW-ленты, вложенные группы (`комната → этаж → all`),
  `HALT`/`REST` («выключить всё» с восстановлением).
* **4-кнопочные слаботочные выключатели** на аналоговых входах:
  «вверх» (вкл) подключается через резистор ~2,4 кОм (на входе ~5 В,
  зона АЦП 128–640), «вниз» (выкл) — напрямую к опорным +10 В
  (зона 641–1024); удержание — автоповтор яркости. Сэмпл:
  [examples/easy/analog_buttons_4button_switch.json](examples/easy/analog_buttons_4button_switch.json).
* **Свет по движению в тёмное время** — паттерн «армирование»:
  node-red днём держит группу `dark` в `DISABLE`, ночью — `ENABLE`;
  датчик движения шлёт `dark/cmd ← XON 60000`, и свет загорается на
  минуту только ночью. Вся временная логика — снаружи, канал — прост.

```mermaid
flowchart LR
    NR["node-red<br/>(расписание день/ночь)"] -->|"dark/ctrl ← ENABLE/DISABLE"| DK["Группа dark"]
    M["Датчик движения"] -->|"dark/cmd ← XON 60000"| DK
    DK -->|"ночь: разрешено"| L["Свет 60 секунд"]
    DK -->|"день: игнорируется"| X["нет реакции"]
```

### 2.7 Безопасность

* **Протечки**: датчик → кран воды (`ON`) + CAN broadcast всем
  контроллерам + статус в HA; кнопка «вода» с `FREEZE 60000`.
* **Пожар**: шлейфы → тревожная группа с CAN itemID 100 → сирены на
  всех контроллерах, каскад остановки вентиляции.
* **Охрана**: группы внутренней/внешней тревоги; работают только в
  состоянии `ENABLE` — постановка/снятие с охраны через `/ctrl`,
  снятие защищено [цифровой подписью](core/command_signature.md).
* **Умный замок двери**: dry-contact интерфейс через опторазвязку —
  реле контроллера на входы замка, оптронные входы на выходы статуса;
  управление — только подписанными командами. Сэмпл:
  [examples/easy/smart_lock_dry_contact_opto.json](examples/easy/smart_lock_dry_contact_opto.json).

Сэмпл:
[examples/complex/safety_water_fire_alarm_can.json](examples/complex/safety_water_fire_alarm_can.json).

### 2.8 Инженерные системы

* **Полив**: бак с датчиками уровня, поливочный и дренажный насосы,
  клапаны зон, счётчик воды, погодная блокировка по дождю. Сэмпл:
  [examples/complex/sprinkler_irrigation.json](examples/complex/sprinkler_irrigation.json).
* **Учёт**: импульсные счётчики воды/газа, счётчик электроэнергии
  Mercury по RS485, наработка насосов. Сэмплы:
  [easy/counters.json](examples/easy/counters.json),
  [easy/energy_meter_mercury.json](examples/easy/energy_meter_mercury.json).

---

## 3. Уровень 3 — распределённая отказоустойчивая система

LightHub позволяет строить систему, в которой **программные узлы
резервируют друг друга**. Ключевые механизмы:

### 3.1 Контроллер с двумя брокерами

В конфигурации можно указать пару MQTT-брокеров — контроллер
переключается на резервный при недоступности основного:

```json
{
  "mqtt": [
    ["floor1", "192.168.1.2"],
    ["floor1", "203.0.113.10"]
  ],
  "syslog": ["203.0.113.10"],
  "topics": { "root": "home" }
}
```

Сэмпл: [examples/complex/broker_redundancy_mqtt.json](examples/complex/broker_redundancy_mqtt.json).

### 3.2 Мост брокеров = единое пространство

Если резервный брокер (например, на второй площадке — в квартире или
офисе) связан с основным **MQTT-мостом**, получается система, в которой:

* при недоступности «домашнего» брокера контроллеры продолжают работать
  через внешний адрес второй площадки — команды и телеметрия не теряются;
* обе корневые ветки топиков (`home/#` и ветка второй площадки) видны
  **в обоих** Home Assistant;
* syslog контроллеров первой площадки пишется на сервер второй — журнал
  переживает аварии локальной сети.

```mermaid
flowchart TB
    subgraph SITE1["Площадка 1: дом"]
        BR1["Брокер 1 + HA<br/>192.168.1.2"]
        C1["floor1"]
        C2["floor2"]
        C3["tech"]
    end
    subgraph SITE2["Площадка 2 (удалённая)"]
        BR2["Брокер 2 + HA<br/>внутр. 192.168.88.2"]
    end
    EXT["Внешний IP площадки 2<br/>203.0.113.10 → проброс на Брокер 2<br/>(доступен только из сети площадки 1)"]

    C1 & C2 & C3 ---|"основной брокер"| BR1
    C1 & C2 & C3 -.->|"резерв (при недоступности основного)<br/>+ syslog"| EXT
    EXT --- BR2
    BR1 <==>|"MQTT bridge:<br/>обе ветки топиков видны в обоих HA"| BR2
```

Такая схема не требует специальной прошивки или логики: только
конфигурация `mqtt` с двумя брокерами и мост на стороне серверов.

---

## 4. Cookbook: кейсы и примеры

| Кейс | Сложность | Сэмпл | Документация |
|---|---|---|---|
| Реле/кнопка | easy | [relay_gpio_switch](examples/easy/relay_gpio_switch.json) | [Типы каналов](core/channel_types_reference.md) |
| Группы света, сцены | easy | [group_lighting_scene](examples/easy/group_lighting_scene.json) | [CH_GROUP](core/technical_channel_types_table.md) |
| Термостат ON/OFF | easy | [thermostat_onoff_relay](examples/easy/thermostat_onoff_relay.json) | [CH_THERMO](core/technical_channel_types_table.md) |
| Счётчики + Mercury | easy | [counters](examples/easy/counters.json) | [CH_MERCURY](core/technical_channel_types_table.md) |
| 4-кнопочный выключатель | easy | [analog_buttons_4button_switch](examples/easy/analog_buttons_4button_switch.json) | [Нажатия кнопок](core/button_presses.md) |
| Умный замок (dry contacts) | easy | [smart_lock_dry_contact_opto](examples/easy/smart_lock_dry_contact_opto.json) | [Подпись команд](core/command_signature.md) |
| Радиаторы: PID + slow-PWM | complex | [pid_heating_batteries](examples/complex/pid_heating_batteries.json) | [1-Wire](integrations/1wire_sensors.md) |
| Тёплый пол | complex | [heating_relayx_floor](examples/complex/heating_relayx_floor.json) | [CH_RELAYX](core/technical_channel_types_table.md) |
| Распределённый PID по CAN | complex | [climate_distributed_pid_can](examples/complex/climate_distributed_pid_can.json) | [CAN](integrations/can_lightspot.md) |
| Вентиляция по CO2 | complex | [co2_ventilation_multivent_zones](examples/complex/co2_ventilation_multivent_zones.json) | [Multivent](modules/multivent_module_description.md) |
| Мультизональный AC | complex | [multizone_ac_vac_motor_dampers](examples/complex/multizone_ac_vac_motor_dampers.json) | [Multivent](modules/multivent_module_description.md) |
| Центральное увлажнение | complex | [central_humidifier_zone_pids](examples/complex/central_humidifier_zone_pids.json) | [CH_HUMIDIFIER](core/technical_channel_types_table.md) |
| Панель Z031 | complex | [climate_panel_z031](examples/complex/climate_panel_z031.json) | [Z031](integrations/z031_panel.md) |
| Антиобледенение (PLC) | complex | [roof_anti_icing_plc_modbus](examples/complex/roof_anti_icing_plc_modbus.json) | — |
| Безопасность + CAN broadcast | complex | [safety_water_fire_alarm_can](examples/complex/safety_water_fire_alarm_can.json) | [CAN](integrations/can_lightspot.md) |
| Полив | complex | [sprinkler_irrigation](examples/complex/sprinkler_irrigation.json) | [Sprinkler](modules/Sprinkler_module.md) |
| Резервирование брокеров | complex | [broker_redundancy_mqtt](examples/complex/broker_redundancy_mqtt.json) | [Работа дистанционно](integrations/work_remotely.md) |

Полный каталог с описаниями — [examples/README.md](examples/README.md).

---

## 5. Чек-лист внедрения

1. **Спроектируйте размещение**: один контроллер на этаж/группу
   помещений + инженерный контроллер рядом с исполнительными
   механизмами. Датчики — где провода; PID — рядом с исполнительниками
   или на инженерном узле; CAN свяжет.
2. **Сеть и адресация**: выделите CAN-адреса контроллерам; их же
   удобно использовать последним октетом IP. Брокер + HA на отдельном
   сервере.
3. **Поднимите уровень 1** (свет, реле, термостаты) на каждом
   контроллере — и проверьте локально, без интеграций.
4. **Добавьте климат**: панели, PID, термоклапаны; каскады уставок.
5. **Соедините по CAN**: назначьте itemID форме `[type, canNum]`,
   протяните `can:[addr, item, suffix]`-маршруты для телеметрии,
   уставок и статусов.
6. **Безопасность**: тревожные группы с broadcast, армирование
   `ENABLE/DISABLE`, подписанные команды для критичных каналов.
7. **Интеграции**: сущности HA (пресеты auto/manual ↔ ENABLE/DISABLE,
   fan percentage ↔ `/fan`), node-red для расписаний.
8. **Отказоустойчивость**: второй брокер, мост, syslog; для удалённой
   площадки — внешний IP с пробросом.
9. Проверяйте конфиги: JSON-синтаксис, ссылочную целостность (item-ссылки,
   члены групп), валидатор диаграмм в документации.

---

## 6. Что даёт такая архитектура

* **Распределённость**: отказ одного контроллера не останавливает дом;
  датчик, регулятор и исполнительник живут там, где им удобно физически.
* **Локальность управления**: кнопки и панели работают без брокера, HA
  и Интернета — интерфейсы равноправны с автоматикой.
* **Отказоустойчивость узлов**: резервный брокер + мост = система, в
  которой программные серверы резервируют друг друга.
* **Расширяемость**: новые контроллеры, светспоты и панели добавляются
  в CAN-шину и конфиг без переделки существующих.
* **Единый язык**: item/itemCmd/execObj — одинаковые команды для лампы,
  PID, кондиционера и сирены; автоматизация пишется один раз.
