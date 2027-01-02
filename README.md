# LightHub

**English** · [Русский](README.ru.md)

LightHub is an open-source home automation controller with open hardware. It runs lighting, heating, ventilation and irrigation locally, even when Home Assistant is offline. Use a LightHub board or a supported Arduino Mega, Due, ESP8266, ESP32, ESP32-C3, STM32, nRF52840 or M5Stack.

[Getting started](documentation/README.en.md) · [Firmware by board](compiled/README.en.md) · [Installation](documentation/hardware/flashing.en.md) · [What's new in v5.1.0](CHANGELOG.md#v510--can-discovery-lightspot-ota-and-firmware-stability)

[LightHub and Home Assistant (RU)](documentation/autonomous_home.md) illustrates how local automation works with voice control, remote access and ESPHome panels. It compares CAN, Fast Modbus, Wiren Board and KNX.

## Start with LightHub Studio

**[LightHub Studio](https://github.com/anklimov/lighthub-studio) is the recommended way to set up and manage LightHub controllers.** This visual editor runs in Home Assistant. Start a new project or open an existing controller's configuration as an interactive diagram. Follow the arrows to see which sensors influence which devices, change settings, and save a version before sending it to the controller.

**How does one ventilation unit serve three rooms?** In this example, each room has a CO₂ sensor. The controller uses those readings to adjust the central unit and the air damper in each room. Select the ventilation block to see its connections and edit its settings.

![LightHub Studio: CO₂ sensors in three rooms, a central ventilation unit and individual dampers](documentation/reference/images/studio-ventilation.png)

The diagram and JSON are two views of the same project. Studio can also publish devices to Home Assistant via MQTT Discovery. Once configured, LightHub runs the local automation even when Home Assistant is offline.

[Add the repository to Home Assistant](https://my.home-assistant.io/redirect/supervisor_add_addon_repository/?repository_url=https%3A%2F%2Fgithub.com%2Fanklimov%2Flighthub-studio) · [Studio quick start](documentation/integrations/lighthub_studio.en.md)

* **Try it without hardware:** create a draft from the button-to-light example. No controller or MQTT broker required.
* **Already running LightHub?** Back up the configuration before upgrading. Use a [build with HTTP API v1](compiled/README.en.md), verify the MAC address and [import a read-only snapshot](documentation/integrations/lighthub_studio.en.md#connect-a-controller). Sending a project replaces the entire configuration and disables automatic portal downloads.
* **Adding a CAN node?** [Discover and bind LightSpot](documentation/integrations/lighthub_studio.en.md#lightspot-and-can), publish its channels through the master, or [update its signed application over CAN](compiled/README.en.md#lightspot-can-ota). Check the master's `can_events`, `can_node` and `can_ota` flags; HTTP API v1 alone does not imply these features.
* **Using ESPHome?** [Connect two ESP32s directly over CAN](esphome/README.en.md) without a server or a LightHub controller, or add a touchscreen to an existing LightHub installation. Studio 1.6 can [export the panel bindings](documentation/integrations/lighthub_studio.en.md#esphome). Build and flash the devices with ESPHome.

## Project links

  * [Article/RU](https://geektimes.ru/post/295109/) 

  * [Project website (RU)](https://www.lazyhome.ru/)

  * [WIKI/RU](https://www.lazyhome.ru/dokuwiki/doku.php?id=start)

  * [Doxygen autodocumentation for developers](https://anklimov.github.io/doxygen/)

  * Documentation: [English](documentation/README.en.md) · [Русский](documentation/README.md)

  * [Latest release notes](https://github.com/anklimov/lighthub/releases)

## LightHub v5.1.0
* Discover CAN nodes in Studio and update [LightSpot applications over CAN](compiled/README.en.md#lightspot-can-ota) with signed packages for 128 KiB and 512 KiB boards.
* [Firmware changes](CHANGELOG.md): corrected PID timeouts and Modbus reads, bounded MQTT topics, Art-Net through channel 512 and hardware PWM on ESP32 and ESP32-C3.
* [HTTP API v1 (RU)](documentation/core/studio_api.md) reports board identity, build features, diagnostics and separate revisions for saved and running configurations. MQTT also reports `$ip` and `$info`.

## What you can connect

The [LightHub board](http://www.lazyhome.ru/index.php/featurerequest) has 16 optically isolated digital inputs, 16 ESD-protected digital/analog I/O pins, eight open-collector outputs (up to 0.5 A/50 V), DMX IN/OUT, Modbus RTU and a 1-Wire interface. On other boards, available interfaces depend on the hardware and build.

* Switches, buttons, analog leak detectors, knobs and [rotary encoders](documentation/core/rotary_encoder.md).
* 1-Wire temperature probes, humidity and CO₂ sensors, and Modbus RTU devices.
* [TTL relay boards](http://ali.pub/2zlosh) for lights and heating, [LED dimmers](http://ali.pub/2zlokp), [AC DMX-512 dimmers](http://ali.pub/2zlont) and [DMX wall panels](http://ali.pub/2zlohe).
* [Irrigation controllers](documentation/modules/Sprinkler_module.md), [multi-zone ventilation](documentation/modules/multivent_module_description.md) and HVAC panels.
* Other controllers and LightSpot nodes without IP addresses on a [two-wire CAN bus](documentation/integrations/can_lightspot.md).

[List of non-expensive compatible components from AliExpress here](http://ppv.alipromo.com/custom/promo.php?hash=pjagwaovaero6vkeabjpkpvy4gznbgkc&landing_id=39661)

![LightHub application diagram](documentation/reference/images/LightHubAppDiagram.png "LightHub application diagram")

A wall switch can operate a light locally while [Home Assistant](https://www.home-assistant.io), [openHAB](https://www.openhab.org/), [Home Remote](http://thehomeremote.com/) or [Node-RED](https://nodered.org/) controls the same light over MQTT. In larger installations, multiple controllers can exchange commands and status through a shared broker.

## Documentation
* [Documentation index](documentation/README.en.md): setup, firmware, JSON configuration, channel types, MQTT API, CLI, integrations and hardware
* [Implementation example](documentation/implementation_example.md) (RU): end-to-end cookbook — from a single controller to a distributed fault-tolerant setup (CAN, dual brokers, HA)
* [Configuration examples](documentation/examples/README.md): ready-to-adapt JSON samples, leveled easy/complex
* [Russian-language Wiki](https://www.lazyhome.ru/dokuwiki/doku.php)
* [Developer documentation site](https://anklimov.github.io/) (Doxygen + developer notes)
* [Legacy browser plugin](https://github.com/anklimov/zeroconf-lighthub) for installations without Home Assistant
* [Release notes](https://github.com/anklimov/lighthub/releases)

## Platform notes

* **LightHub 2.1+ and Arduino Due** use hardware DMX IN/OUT on USART1 (pins 18/19) and Modbus on USART2. Choose `lighthub21` for W5500 on CS 53 or `due` for a standard Ethernet Shield on CS 10.
* **Arduino Mega** supports Wiznet W5100/W5500 and has limited RAM. The stock `mega2560` build selects pin 18 for DMX OUT. Use HEX over USB. The `mega2560-optiboot` build requires Optiboot.
* **ESP8266, ESP32, ESP32-C3 and M5Stack** use Wi-Fi. Use PlatformIO for the first installation. UART, DMX and CAN support depend on the board and flags.
* **STM32** supports Wiznet, ENC28J60 or a CAN-only LightSpot configuration. Separate builds are available for the nRF52840 DK and [Controllino](http://controllino.biz/).

## Custom build flags

Check the [environment](platformio.ini) and its [stock flags](build-flags/) first. For local options, add `-D` definitions to `custom-build-flags/build_flags_<environment>`. The following examples and defaults vary by target.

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
* RESTART_LAN_ON_MQTT_ERRORS //reinit LAN if many mqtt errors occurred
* DEVICE_NAME short handy device name which is used instead of mac for download config http://{MY_CONFIG_SERVER}/{DEVICE_NAME}_config.json
* SYSLOG_ENABLE enable UDP SYSLOG support feature(under DEVELOPMENT) that must be configured through config file
* WITH_PRINTEX_LIB use PrintEx library (develop experimental feature)
* CSSHDC_DISABLE //Disable CS811 and HDC1080 sensors support
* FASTLED - using FASTLED library instead default ADAFRUIT_LED
* SCALE_VOLUME_100 using 0..100 scaling in /set topics instead 0.255 (default)




## Default compilation behavior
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

