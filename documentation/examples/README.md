# Примеры конфигураций LightHub

Готовые JSON-конфигурации для типовых кейсов. Примеры организованы по
**уровням сложности** — от тривиальных до распределённых
многоконтроллерных — и служат cookbook'ом к
[Примеру реализации](../implementation_example.md).

* **[easy/](easy/)** — тривиальные кейсы: один драйвер, одно понятие.
  Минимальные конфиги для старта и проверки железа.
* **[complex/](complex/)** — составные и распределённые кейсы: несколько
  подсистем, CAN-взаимодействие контроллеров, панели, мультизональный
  климат, безопасность, резервирование.

Каждый пример — законченный конфиг: адаптируйте пины, адреса и топики
под своё оборудование. Все примеры проверены на синтаксическую
корректность JSON и ссылочную целостность (члены групп и `item`-ссылки
существуют).

---

## Уровень easy — тривиальные кейсы

### Свет, реле, кнопки

| Файл | Кейс | Документация |
|------|------|--------------|
| [relay\_gpio\_switch.json](easy/relay_gpio_switch.json) | Реле на GPIO: насос, бойлер, вентилятор; управление кнопкой | [Типы каналов](../core/channel_types_reference.md) |
| [dimmer\_pwm\_gpio.json](easy/dimmer_pwm_gpio.json) | PWM-диммер света и скорости вентилятора, группа каналов | [CH\_PWM](../core/technical_channel_types_table.md) |
| [rgbw\_led\_strip.json](easy/rgbw_led_strip.json) | RGBW-лента (DMX RGBW, 4 канала) | [CH\_RGBW](../core/technical_channel_types_table.md) |
| [led\_spiled\_neopixel.json](easy/led_spiled_neopixel.json) | Адресуемая NeoPixel-лента, управление диапазоном пикселей | [CH\_SPILED](../core/technical_channel_types_table.md) |
| [group\_lighting\_scene.json](easy/group_lighting_scene.json) | Группировка светильников, пересекающиеся группы (сцены) | [CH\_GROUP](../core/technical_channel_types_table.md) |
| [buttons\_and\_rotary.json](easy/buttons_and_rotary.json) | Кнопки: одиночные/двойные/тройные/длительные нажатия, repeat; rotary-энкодер (яркость, цвет) | [Нажатия кнопок](../core/button_presses.md), [Энкодер](../core/rotary_encoder.md) |
| [analog\_buttons\_4button\_switch.json](easy/analog_buttons_4button_switch.json) | 4-кнопочный слаботочный выключатель на аналоговом входе: «вверх» через резистор (~5 В), «вниз» напрямую к опорным +10 В; подзоны `act`/`map` [128,640]/[641,1024], автоповтор яркости при удержании | [Несколько кнопок на одном входе](../core/button_presses.md) |

### Простой климат

| Файл | Кейс | Документация |
|------|------|--------------|
| [thermostat\_onoff\_relay.json](easy/thermostat_onoff_relay.json) | Простой ON/OFF термостат на реле (бак, пол) | [CH\_THERMO](../core/technical_channel_types_table.md) |
| [garden\_relay\_thermostat\_1wire.json](easy/garden_relay_thermostat_1wire.json) | Сад/теплица: реле, термостат, 1-Wire датчики, дискретные входы | [1-Wire](../integrations/1wire_sensors.md) |
| [ac\_haier\_control.json](easy/ac_haier_control.json) | Кондиционер Haier по UART (родной протокол) | [CH\_AC](../core/technical_channel_types_table.md) |
| [humidifier\_control.json](easy/humidifier_control.json) | Паровой увлажнитель: насос, промывочный клапан, датчик давления, зоны | [CH\_HUMIDIFIER](../core/technical_channel_types_table.md) |
| [sonoff\_s26\_humidity\_controller\_example.json](easy/sonoff_s26_humidity_controller_example.json) | Sonoff S26 (ESP8266): PID влажности, реле, DHT22 | [Примеры конфигураций](../core/configuration_examples.md) |
| [smart\_lock\_dry\_contact\_opto.json](easy/smart_lock_dry_contact_opto.json) | Умный замок с dry-contact интерфейсом через опторазвязку: реле → входы замка, оптронные входы ← выходы статуса; тревога при открытии двери | [Входы/выходы](../hardware/pins_io.md), [Подпись команд](../core/command_signature.md) |

### Датчики, счётчики, исполнительные механизмы

| Файл | Кейс | Документация |
|------|------|--------------|
| [counter\_energy\_monitoring.json](easy/counter_energy_monitoring.json) | Виртуальный счётчик-сумматор (тарифные импульсы) | [CH\_COUNTER](../core/technical_channel_types_table.md) |
| [counters.json](easy/counters.json) | Импульсные счётчики воды/газа/подпитки + счётчик электроэнергии Mercury по RS485 | [CH\_MERCURY](../core/technical_channel_types_table.md) |
| [energy\_meter\_mercury.json](easy/energy_meter_mercury.json) | Трёхфазный счётчик электроэнергии «Меркурий» по RS485 | [CH\_MERCURY](../core/technical_channel_types_table.md) |
| [damper\_motor\_feedback.json](easy/damper_motor_feedback.json) | Моторная задвижка с обратной связью (аналоговый датчик положения) | [CH\_MOTOR](../core/technical_channel_types_table.md) |
| [ventilation\_fan\_monitoring.json](easy/ventilation_fan_monitoring.json) | Мониторинг вентилятора: реле скоростей, датчик температуры | [Примеры конфигураций](../core/configuration_examples.md) |

### Legacy

| Файл | Кейс | Примечание |
|------|------|------------|
| [modbus\_ac\_dimmer\_legacy.json](easy/modbus_ac_dimmer_legacy.json) | AC-диммер по Modbus (старый драйвер CH\_MODBUS) | Для новых проектов используйте CH\_MBUS (14) |

---

## Уровень complex — составные и распределённые кейсы

### Климат: отопление, вентиляция, кондиционирование

| Файл | Кейс | Документация |
|------|------|--------------|
| [pid\_heating\_batteries.json](complex/pid_heating_batteries.json) | PID-регулирование батарей отопления через slow-PWM реле (RELAYX), датчики 1-Wire | [CH\_PID](../core/technical_channel_types_table.md), [1-Wire](../integrations/1wire_sensors.md) |
| [heating\_relayx\_floor.json](complex/heating_relayx_floor.json) | Тёплый пол: PID + медленный PWM (RELAYX), защита по времени | [CH\_RELAYX](../core/technical_channel_types_table.md) |
| [heating\_thermostat\_and\_water\_leak.json](complex/heating_thermostat_and_water_leak.json) | Отопление всего дома, термостаты по комнатам, вход протечки | [Примеры конфигураций](../core/configuration_examples.md) |
| [climate\_distributed\_pid\_can.json](complex/climate_distributed_pid_can.json) | **Распределённый климат**: PID с CAN itemID — датчик живёт на другом контроллере (`can:[addr,item,"val"]`), каскад уставки уходит в зону мультизонального AC третьего контроллера | [CAN и lightspot](../integrations/can_lightspot.md), [Пример реализации](../implementation_example.md) |
| [co2\_ventilation\_multivent\_zones.json](complex/co2_ventilation_multivent_zones.json) | **Приточная вентиляция по CO2**: вентустановка по Modbus, MULTIVENT-зоны с PWM-задвижками на этажном контроллере, PID по CO2 (S8), погода broadcast | [Модуль Multivent](../modules/multivent_module_description.md) |
| [multivent\_ventilation.json](complex/multivent_ventilation.json) | Многозональная вентиляция: центральная установка (MBUS), зоны с PID и PWM-задвижками | [Модуль Multivent](../modules/multivent_module_description.md) |
| [multizone\_ac\_vac\_motor\_dampers.json](complex/multizone_ac_vac_motor_dampers.json) | **Мультизональный кондиционер**: центральный блок по Modbus + VAC-координатор зон + моторные задвижки с обратной связью + каскад fan на панель | [Модуль Multivent](../modules/multivent_module_description.md) |
| [central\_humidifier\_zone\_pids.json](complex/central_humidifier_zone_pids.json) | **Центральное увлажнение**: насос/промывка/давление, клапаны зон, зонные PID влажности со статусами на панели и счётчиком наработки | [CH\_HUMIDIFIER](../core/technical_channel_types_table.md) |
| [climate\_panel\_z031.json](complex/climate_panel_z031.json) | Климатическая панель Z031-2C0 (Modbus RTU 8E1): уставки, аварии, увлажнение, тёплый пол, кондиционер | [Панель Z031](../integrations/z031_panel.md) |
| [roof\_anti\_icing\_plc\_modbus.json](complex/roof_anti_icing_plc_modbus.json) | **Антиобледенение кровли**: мониторинг и управление автономной системой на внешнем PLC (регистры вкл/выкл контуров, уставки термостата, snowtime, остаток времени) | [Пример реализации](../implementation_example.md) |
| [sensors\_modbus\_co2.json](complex/sensors_modbus_co2.json) | CO2-датчик Sensair S8 и термометр по Modbus; PID по CO2 выдаёт запрос воздуха | [Настройка Modbus](../integrations/modbus_setup.md) |
| [modbus\_panel\_lh22\_test.json](complex/modbus_panel_lh22_test.json) | Стенд LH22: Z031-панель, S8 CO2, термометр, DHT, датчики влажности, PWM, DMX | [Настройка Modbus](../integrations/modbus_setup.md) |

### Освещение

| Файл | Кейс | Документация |
|------|------|--------------|
| [lighting\_dmx\_full\_house.json](complex/lighting_dmx_full_house.json) | Большой дом: DMX-освещение, группы, реле, PWM, термостат, входы | [Примеры конфигураций](../core/configuration_examples.md) |
| [lighting\_dmx\_rgb\_multizone.json](complex/lighting_dmx_rgb_multizone.json) | Многозональный DMX: RGB, диммеры, legacy Modbus-диммеры, Vacom | [Примеры конфигураций](../core/configuration_examples.md) |

### Безопасность

| Файл | Кейс | Документация |
|------|------|--------------|
| [safety\_water\_fire\_alarm\_can.json](complex/safety_water_fire_alarm_can.json) | **Распределённая безопасность**: протечки → кран + CAN broadcast, пожар → broadcast всем контроллерам, тревожные группы с CAN itemID (постановка/снятие охраны через ENABLE/DISABLE), свет по движению в тёмное время | [Пример реализации](../implementation_example.md), [CAN и lightspot](../integrations/can_lightspot.md) |

### Полив

| Файл | Кейс | Документация |
|------|------|--------------|
| [sprinkler\_irrigation.json](complex/sprinkler_irrigation.json) | Автополив: бак с поплавками, насосы, дренаж, клапаны зон, водосчётчик | [Модуль Sprinkler](../modules/Sprinkler_module.md) |

### Распределённая инфраструктура

| Файл | Кейс | Документация |
|------|------|--------------|
| [can\_two\_controllers.json](complex/can_two_controllers.json) | Два контроллера по CAN: панель Z031 на одном, вентиляция/увлажнение на другом; маршрутизация `can:[addr, item, suffix]` | [CAN и lightspot](../integrations/can_lightspot.md) |
| [broker\_redundancy\_mqtt.json](complex/broker_redundancy_mqtt.json) | **Резервирование брокеров**: два MQTT-сервера в конфиге (локальный + внешний IP второй площадки), syslog на удалённый сервер; в связке с мостом брокеров — отказоустойчивая система | [Работа дистанционно](../integrations/work_remotely.md), [Пример реализации](../implementation_example.md) |

---

## Как адаптировать пример

1. **MQTT**: укажите имя контроллера и адрес брокера; при необходимости —
   `topics.root` (корень топиков) и `syslog`. Для отказоустойчивости
   задайте пару брокеров (см. [broker\_redundancy\_mqtt.json](complex/broker_redundancy_mqtt.json)).
2. **Пины**: сверьте номера GPIO с распиновкой вашей платы
   ([pins\_io](../hardware/pins_io.md)); отрицательный пин инвертирует
   выход.
3. **Аппаратные адреса**: Modbus-адреса устройств, адрес CAN-контроллера.
4. **Item-имена**: переименуйте под вашу схему; имена топиков MQTT
   строятся из `root` + имя контроллера/`s_out` + имя item.
5. Конфигурация загружается контроллером как описано в
   [работе с файлом конфигурации](../core/config_file_workflow.md).

Сквозной обзор всех кейсов вместе — от простого одиночного контроллера
до распределённой отказоустойчивой системы — см. в
[Примере реализации](../implementation_example.md).
