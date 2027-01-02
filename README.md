# LightHub
LightHub is a Flexible open-software and open-hardware Smart Home controller for Arduino-Mega, Arduino Due, ESP8266, ESP32, ESP32-C3, STM32, NRF52840 and M5Stack.

**[LightHub и Home Assistant: один дом, два ритма](documentation/autonomous_home.md)** · Как связать приложение, Алису и ИИ с автономными контроллерами и панелями ESPHome. В картинках и на примерах: CAN, «Быстрый Modbus», Wiren Board и KNX.

## Start with LightHub Studio

**[LightHub Studio](https://github.com/anklimov/lighthub-studio) is the recommended way to set up and manage LightHub controllers.** This visual editor runs in Home Assistant. Start a new project or open an existing controller's configuration as an interactive diagram. Follow the arrows to see which sensors influence which devices, change settings, and save a version before sending it to the controller.

**How does one ventilation unit serve three rooms?** In this example, each room has a CO₂ sensor. The controller uses those readings to adjust the central unit and the air damper in each room. Select the ventilation block to see its connections and edit its settings.

![LightHub Studio: CO₂ sensors in three rooms, a central ventilation unit and individual dampers](documentation/reference/images/studio-ventilation.png)

The diagram and JSON are two views of the same project. Studio can also publish devices to Home Assistant via MQTT Discovery. Once configured, LightHub runs the local automation even when Home Assistant is offline.

[Add the repository to Home Assistant](https://my.home-assistant.io/redirect/supervisor_add_addon_repository/?repository_url=https%3A%2F%2Fgithub.com%2Fanklimov%2Flighthub-studio) · [Быстрый старт на русском](documentation/integrations/lighthub_studio.md) · [Firmware by board](compiled/README.md)

* **Try it without hardware:** open **Новый проект → Кнопка → свет → Создать черновик**. No controller or MQTT broker required.
* **Already running LightHub?** Back up the configuration before upgrading. Use a [build with HTTP API v1](compiled/README.md), verify the MAC and choose **Подключить → Только снимок → Проверить и импортировать**. Sending a project replaces the entire configuration and disables automatic portal downloads.
* **Adding a CAN node?** [Discover and bind LightSpot](documentation/integrations/lighthub_studio.md#lightspot-и-шина-can), publish its channels through the master, or [update its signed application over CAN](documentation/integrations/can_ota.md). Check the master's `can_events`, `can_node` and `can_ota` flags; HTTP API v1 alone does not imply these features.
* **Using ESPHome?** Studio 1.6 recognizes ESPHome nodes on CAN and exports [remote channel bindings for a separate panel](esphome/README.md#привязки-панели-из-studio). Build and flash ESPHome devices with ESPHome.

## Project links

  * [Article/RU](https://geektimes.ru/post/295109/) 

  * [Project website (RU)](https://www.lazyhome.ru/)

  * [WIKI/RU](https://www.lazyhome.ru/dokuwiki/doku.php?id=start)

  * [Doxygen autodocumentation for developers](https://anklimov.github.io/doxygen/)

  * [In-repo documentation (RU)](documentation/README.md)

  * [Latest release notes](https://github.com/anklimov/lighthub/releases)

## LightHub v5.1.0
* Discover CAN nodes in Studio and update [LightSpot applications over CAN](documentation/integrations/can_ota.md) with signed packages for 128 KiB and 512 KiB boards.
* [Firmware changes](CHANGELOG.md): corrected PID timeouts and Modbus reads, bounded MQTT topics, Art-Net through channel 512 and hardware PWM on ESP32 and ESP32-C3.
* [Controller API v1](documentation/core/studio_api.md) — board identification, build features, diagnostics and separate revisions for saved and running configurations. MQTT now also reports `$ip` and `$info`.
* Full-featured CAN driver released — controller-to-controller communication over 2-wire CAN bus, "lightspot" non-IP peripheral controllers ([CAN docs](documentation/integrations/can_lightspot.md))
* Sprinkler controller module (CH 23) released — autonomous water-tank watering system ([docs](documentation/modules/Sprinkler_module.md))
* Multivent module (CH 18) — multi-zone ventilation/HVAC control ([docs](documentation/modules/multivent_module_description.md))
* Rotary encoder input (T:32) with profiles ([docs](documentation/core/rotary_encoder.md))

It may operate both: 
* On [especially designed hardware board](http://www.lazyhome.ru/index.php/featurerequest) with 16 optocoupled digital inputs, 16 ESD protected digital/analog Inputs/outputs, 8 open-collector outputs (up to 0.5A/50V), DMX IN/OUT, MODBUS RTU and hardware 1-wire support circuit.
* On plain Arduino MEGA 2560, Arduino DUE, ESP8266, ESP32 and even on [Controllino](http://controllino.biz/)
(Controllino is not tested enough)

Lighthub allows connecting together:
* Contact sensors (switches, buttons etc)
* Analog sensors (Leak detectors, Knobs etc)
* 1-Wire temperature sensors (up to 20 on single bus)
* Temperature/Humidity/CO2 sensors: DHT22, CS811, HDC1080 and any type of Modbus connected devices
* Standard nonexpensive Relay board with TTL inputs, [like this](http://ali.pub/2zlosh) to control AC powered lamps, floor heaters, boilers etc
* [Standard nonexpensive LED dimmers](http://ali.pub/2zlokp) and [AC DMX-512 dimmers](http://ali.pub/2zlont)
* Modbus RTU devices (Currently, possible to control any type of Modbus devices - e.c dimmers, sensors, wall climate panels, HVAC e.t.c
* Simple DMX wall sensor panel [like this](http://ali.pub/2zlohe)

[List of non-expensive compatible components from AliExpress here](http://ppv.alipromo.com/custom/promo.php?hash=pjagwaovaero6vkeabjpkpvy4gznbgkc&landing_id=39661)

![LightHub application diagram](documentation/reference/images/LightHubAppDiagram.png "LightHub application diagram")

Where is possible both, to configure local control/mapping between inputs and outputs (light, floor heating thermostats) and remote control from MQTT enabled software and between controllers. At the moment, LightHub tested and perfectly working with following set of complementary free software:
* [HomeAssistant](https://www.home-assistant.io) - the best choice of HomeAutomation system
* [Openhab or Openhab2 Smarthome software](http://www.openhab.org/)
Openhab provides own native mobile app both, for IoS and Android, and even allow you to use Apple's HomeKit and Google Home to say "Siri, turn on light in bedroom" or "Hey Google, set bedroom light to Red" but requires some server to be installed in-premises (Raspberry PI with [Openhabian](https://docs.openhab.org/installation/openhabian) will good enough)
* [HomeRemote mobile client](http://thehomeremote.com/)
Home Remote mobile applicatios for IoS and Android requires just MQTT broker to be working. Any Cloud-based MQTT broker, like [CloudMQTT](https://www.cloudmqtt.com/) will enough to serve average household, even with free account. 
* [Node-Red](https://nodered.org/)  Possibly, the best solution to deploy event-based authomation and scripting on top of MQTT/LightHub. The easy to use universal and visual tool to wire many different devices in single system. Having own Dashbord which allow control from web/mobile web, even without mobile apps (excelent co-working with OpenHab and HomeRemote)

Scalability of Lighthub is virtually unlimited: Setup so many controllers you needed in most convenient places of your house - MQTT broker will allow controllers communicate each other and with Openhab/NodeRed/HomeRemote and propagate commands across network.

# Documentation
* [In-repo documentation index](documentation/README.md) (RU): JSON configuration, channel types, MQTT API, CLI, integrations (CAN, Modbus, 1-Wire, HA/OpenHAB), hardware
* [Implementation example](documentation/implementation_example.md) (RU): end-to-end cookbook — from a single controller to a distributed fault-tolerant setup (CAN, dual brokers, HA)
* [Configuration examples](documentation/examples/README.md): ready-to-adapt JSON samples, leveled easy/complex
* [Russian-language Wiki](https://www.lazyhome.ru/dokuwiki/doku.php)
* [Developer documentation site](https://anklimov.github.io/) (Doxygen + developer notes)
* [Legacy browser plugin](https://github.com/anklimov/zeroconf-lighthub) for installations without Home Assistant
* [Release notes](https://github.com/anklimov/lighthub/releases)

# Platforms specific details:

**AVR** version (Arduino Mega) is basic, long time in production and have most functions
* DMX-out is software (DMXSimple) on pin3, can be re-defined to PIN 18 (USART1 TX)
* DMX-in - hardware
* WIZNET 5100 and 5500 Ethernets are supported
* Modbus on USART2
* Very limited in terms of RAM available
* OptiBoot bootloader recommended

**SAM3X8E** (Arduino DUE): (Tested. In production. Recomended hardware at current moment)
* Reachest funcionality from all possible options
* both, DMX-in and DMX-out are hardware USART based. Use USART1 (pins 18 and 19) for DMX-out and DMX-in
* WIZNET 5100 and 5500 Ethernets are supported
* Modbus on USART2

**ESP8266, ESP32, ESP32-C3**: (Tested)
* DMX-OUT on USART1 TX
* DMX-IN - disabled - not possible to deploy in ESP8266
* Modbus - disabled on ESP8266, Might be configured  on USART0 instead CLI/DEBUG, on ESP32 binded with UART2
* Uses Wifi interface instead wired connection
* ESP32 supports CAN bus (GPIO 35 RX / GPIO 5 TX)

**STM32**: (Tested)
* Ethernet via ENC28J60 (stm32-enc2860), CAN bus, no-IP build (stm32-noip) for lightspot over CAN

**NRF52840**: (Tested)
* WiFi + Ethernet (Wiznet)

**LightHub21**: DUE-based board with CAN (lightspot gateway)

**M5Stack / Controllino**: early development stage

# Custom build flags

* MY_CONFIG_SERVER=192.168.1.1 // address of external JSON-config http://192.168.1.1/de-ad-be-ef-fe-00.config.json
* WATCH_DOG_TICKER_DISABLE //disable wdt feature
* USE_1W_PIN=49 // use direct connection to 1W devices on 49 pin, no I2C bridge DS2482-100
* SD_CARD_INSERTED // enable sd-card support and fix lan starting
* SERIAL_BAUD=115200 // set baud rate for console on Serial0
* Wiz5500 //Use Wiznet 5500 library instead universal Wiznet
* Wiz5100 //Use Wiznet 5500 library instead universal Wiznet
* DISABLE_FREERAM_PRINT // disable printing free Ram in bytes
* CUSTOM_FIRMWARE_MAC=de:ad:be:ef:fe:00 //set firmware macaddress
* DMX_DISABLE //disable DMX support
* MODBUS_DISABLE // disable old Modbus driver 
* MBUS_DISABLE  // disable new Modbus driver 
* MODBUS_TX_PIN=13
* OWIRE_DISABLE // disable OneWire support
* ARTNET_ENABLE //Enable Artnet protocol support
* AVR_DMXOUT_PIN=18 // Set Pin for DMXOUT on megaatmega2560
* CONTROLLINO //Change Modbus port, direction pins and Wiznet SS pins to be working on [Controllino](http://controllino.biz/)
* LAN_INIT_DELAY=2000 // set lan init delay for Wiznet ethernet shield
* ESP_WIFI_AP=MYAP // esp wifi access point name
* ESP_WIFI_PWD=MYPWD // esp wifi access point password
* WIFI_MANAGER_DISABLE //Disable wifi manager for esp8266
* COUNTER_DISABLE //disable Counter, Uptime input support (for RAM savings on mega2560)
* DHT_DISABLE //disable DHT input support (for RAM savings on mega2560)
* PID_DISABLE // Disable PID regulator
* STATUSLED // Enable RGB status led on pins 50,51,52 (DUE only)
* DMX_SMOOTH //Smooth transition on DMX channels (DUE only)
* OTA_ENABLE (updated) // Enable Other The Air firmware upload
* W5500_CS_PIN=53 //Defines CS pin for Ethernet adapter (10-th by default)
* WIFI_ENABLE //Enable WiFi for ESP (Wiznet by default)
* SPILED_DISABLE //Disable SPI LED library
* AC_DISABLE //Disable UART Hayer Air condition driver
* M5STACK //Logging to M5Stack OLED screen
* NO_HOMIE //Disable HOMIE discovery topics
* BRIGHT_STEP //Scale DMX bright - Table1
* BRIGHT_LOG //Scale DMX bright - Table2
* MCP23017 allow I2C input port extender on MCP23017 chip
* RESTART_LAN_ON_MQTT_ERRORS //reinit LAN if many mqtt errors occured
* DEVICE_NAME short handy device name which is used instead of mac for download config http://{MY_CONFIG_SERVER}/{DEVICE_NAME}_config.json
* SYSLOG_ENABLE enable UDP SYSLOG support feature(under DEVELOPMENT) that must be configured through config file
* WITH_PRINTEX_LIB use PrintEx library (develop experimental feature)
* CSSHDC_DISABLE //Disable CS811 and HDC1080 sensors support
* FASTLED - using FASTLED library instead default ADAFRUIT_LED
* SCALE_VOLUME_100 using 0..100 scaling in /set topics instead 0.255 (default)




# Default compilation behavior:
* Config server: lazyhome.ru (hosting of config files available for all registred users of portal - see MyDevices tab)
* Watchdog enabled
* 1-Wire communication with DS2482-100 I2C driver
* No SD
* Serial speed 115200
* Wiznet 5100 (for MEGA & DUE)
* Free Ram printing enabled
* de:ad:be:ef:fe:ff default MAC address for MEGA (on ESPx, DUE - using hardware defined MAC by default) 
* DMX support enabled
* Modbus support enabled
* OneWire support enabled
* Artnet disabled
* LAN_INIT_DELAY=500 //ms
* Defailt MQTT broadcast input topic: myhome/in
* Default MQTT topic to publish device status: myhome/s_out
* Default Alarm output topic: alarm
* DHT, Counter, Uptime support enabled
* Wifi manager for esp8266/esp32 enabled
* RESTART_LAN_ON_MQTT_ERRORS disabled
* DEVICE_NAME disabled
* SYSLOG_ENABLE disabled
* WITH_PRINTEX_LIB disabled, using Streaming library
* CS811 and HDC1080 sensors support are enabled

