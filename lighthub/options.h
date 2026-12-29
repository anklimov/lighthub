#pragma once
#include <Arduino.h>

// PID: do not filter (scale/clamp) the regulator output
#ifndef NOT_FILTER_PID_OUT
#define NOT_FILTER_PID_OUT 1
#endif

#define DHCP_ATTEMPTS_FALLBACK 3 // DHCP attempts before falling back to static IP
#define TENS_FRACT_LEN 2  // fraction digits of "tens" fixed-point values
#define TENS_BASE 100     // scale factor of "tens" fixed-point values

#define DEFAULT_FILESIZE_LIMIT 65535 // max download size in bytes
// Max JSON config size, per platform
#ifndef MAX_JSON_CONF_SIZE

#if defined(__SAM3X8E__)
#define MAX_JSON_CONF_SIZE 65535
#elif defined(ARDUINO_ARCH_AVR)
#define MAX_JSON_CONF_SIZE 4096
#elif defined(ARDUINO_ARCH_ESP32)
#define MAX_JSON_CONF_SIZE 65535
#else
#define MAX_JSON_CONF_SIZE 32000
#endif

#endif

#if defined(MDNS_ENABLE) || defined(OTA_ENABLE)
    #ifndef OTA_PORT
    #define OTA_PORT  65280
    #endif
#endif    

// Configuration of drivers enabled
#define SYSLOG_LOCAL_SOCKET 514

#ifndef MODBUS_UART_RX_PIN
#define MODBUS_UART_RX_PIN -1 // UART RX pin for the Modbus RS485 bus
#endif

#ifndef MODBUS_UART_TX_PIN
#define MODBUS_UART_TX_PIN -1 // UART TX pin for the Modbus RS485 bus
#endif

#ifndef FASTLED
#define ADAFRUIT_LED
#endif
// ADAFRUIT library allow to dynamically configure SPI LED Strip Parameters

// If not defined ADAFRUIT_LED - FastLED library will be used instead
// And strip type, pin, order must defined on compilation time
#ifndef CONTROLLER
#define CONTROLLER TM1809 // Default LED strip controller type
#endif

#ifndef SCALE_VOLUME_100
#define SCALE_VOLUME_100 false
#endif

#ifndef DATA_PIN
#define DATA_PIN 4 // LED strip data (DIN) pin
#endif

#ifndef ORDER
#define ORDER BRG // LED strip color order
#endif

// RS485 transceiver direction (DE/RE) control pin
#ifndef MODBUS_TX_PIN
#if defined(ARDUINO_ARCH_STM32)
#define TXEnablePin -1 // STM32 pin 13 is SWDIO; select a free DE/RE pin if needed
#else
#define TXEnablePin 13
#endif
#else
#define TXEnablePin MODBUS_TX_PIN
#endif

//#define ESP_EEPROM_SIZE 2048

#ifndef AVR_DMXOUT_PIN
#define AVR_DMXOUT_PIN 18 // Software DMX output pin on AVR
#endif

#define WIFI_TIMEOUT 60000UL            // Max time waiting for a WiFi connection
#define TIMEOUT_RECONNECT 10000UL       // Delay before retrying an MQTT reconnect
#define TIMEOUT_REINIT 5000UL           // Delay before re-initializing the LAN
#define TIMEOUT_RELOAD 30000UL          // Delay before reloading the config
#define TIMEOUT_RETAIN 8000UL           // Delay while publishing retained states
#define TIMEOUT_REINIT_NOT_CONFIGURED 120000UL // Longer re-init when not yet configured
#define INTERVAL_1W 5000UL              // 1-Wire temperature poll interval (ms)
#define PERIOD_THERMOSTAT_FAILED (600 * 1000UL) //16000 sec (4h) max

//#define T_ATTEMPTS 200
//#define IET_TEMP     0
//#define IET_ATTEMPTS 1
#ifndef THERMO_GIST_CELSIUS
#define THERMO_GIST_CELSIUS 1. // Thermostat hysteresis / dead-band (deg C)
#endif

#ifndef THERMO_OVERHEAT_CELSIUS
#define THERMO_OVERHEAT_CELSIUS 38. // Thermostat overheat alarm threshold
#endif

#ifndef FM_OVERHEAT_CELSIUS
#define FM_OVERHEAT_CELSIUS 40. // Fan/AC overheat alarm threshold
#endif

#ifndef MIN_VOLUME
#define MIN_VOLUME 20 // Minimum LED strip brightness
#endif

#ifndef INIT_VOLUME
#define INIT_VOLUME 30 // Initial LED strip brightness on power-up
#endif

/*
#define MAXFLASHSTR 32
#define PWDFLASHSTR 16
#define EEPROM_SIGNATURE "LHCF"
#define EEPROM_SIGNATURE_LENGTH 4

#define OFFSET_MAC 0
#define OFFSET_IP OFFSET_MAC+6
#define OFFSET_DNS OFFSET_IP+4
#define OFFSET_GW OFFSET_DNS+4
#define OFFSET_MASK OFFSET_GW+4
#define OFFSET_CONFIGSERVER OFFSET_MASK+4
#define OFFSET_MQTT_PWD OFFSET_CONFIGSERVER+MAXFLASHSTR
#define OFFSET_SIGNATURE OFFSET_MQTT_PWD+PWDFLASHSTR
#define EEPROM_offset_NotAlligned OFFSET_SIGNATURE+EEPROM_SIGNATURE_LENGTH
#define EEPROM_offsetJSON EEPROM_offset_NotAlligned + (4 -(EEPROM_offset_NotAlligned & 3))
//#define EEPROM_offsetJSON IFLASH_PAGE_SIZE
#define EEPROM_FIX_PART_LEN EEPROM_offsetJSON-OFFSET_MAC
*/

#ifndef INTERVAL_CHECK_INPUT
#define INTERVAL_CHECK_INPUT  11 // ms between digital input scans
#endif

#define INTERVAL_CHECK_ULTRASONIC 100 // ms between ultrasonic sensor reads

#ifndef TIMER_CHECK_INPUT
#define TIMER_CHECK_INPUT  15 // ms between timer (pulse-count) input scans
#endif
#ifndef INTERVAL_CHECK_SENSOR
#define INTERVAL_CHECK_SENSOR  5000 // ms between periodic sensor polls
#endif

#define INTERVAL_SLOW_POLLING 1000 // ms between slow item polls
//#define INTERVAL_POLLING      100
#ifndef THERMOSTAT_CHECK_PERIOD
#define THERMOSTAT_CHECK_PERIOD 30000 // ms between thermostat control checks
#endif

#ifndef OW_UPDATE_INTERVAL
#define OW_UPDATE_INTERVAL 5000 // ms between 1-Wire update cycles
#endif

#ifndef MODBUS_SERIAL_BAUD
#define MODBUS_SERIAL_BAUD 9600 // Modbus RS485 baud rate
#endif

#ifndef MODBUS_SERIAL_PARAM
#define MODBUS_SERIAL_PARAM SERIAL_8N1 // Modbus RS485 framing
#endif

/*
#ifndef MODBUS_TCP_BAUD
#define MODBUS_TCP_BAUD 9600
#endif

#ifndef MODBUS_TCP_PARAM
#define MODBUS_TCP_PARAM SERIAL_8N1
#endif
*/

#define MODBUS_FM_BAUD 9600      // VACOM/FM Modbus device baud rate
#define MODBUS_FM_PARAM  SERIAL_8N1 // VACOM/FM Modbus device framing

#ifndef SERIAL_BAUD
#define SERIAL_BAUD 115200 // Debug serial baud rate
#endif

// Default MAC used when the chip provides no unique ID
#ifndef CUSTOM_FIRMWARE_MAC
#define DEFAULT_FIRMWARE_MAC {0xDE, 0xAD, 0xBE, 0xEF, 0xFE, 0xFF}
#endif

// Remote configuration server (MY_CONFIG_SERVER overrides the default)
#ifndef MY_CONFIG_SERVER
#define CONFIG_SERVER "lazyhome.ru"
#else
#define CONFIG_SERVER QUOTE(MY_CONFIG_SERVER)
#endif

#ifndef HOMETOPIC
#define HOMETOPIC  "myhome" // Root of all MQTT topics
#endif

//Default output topic
#ifndef OUTTOPIC
#define OUTTOPIC "s_out"
#endif

//Topic to receive CLI commands
#ifndef CMDTOPIC
#define CMDTOPIC "$command"
#endif

//Default broadcast topic
#ifndef INTOPIC
#define INTOPIC  "in"
#endif

#define MQTT_SUBJECT_LENGTH 20 // Max length of an MQTT subject name
#define MQTT_TOPIC_LENGTH 64   // Max length of a full MQTT topic

// Feature enable/disable toggles
#ifndef DMX_DISABLE
#define _dmxin
#define _dmxout
#endif

#ifndef OWIRE_DISABLE
#define _owire
#endif

#if !(defined  (MODBUS_DISABLE) && defined (MBUS_DISABLE))
#define _modbus
#endif

#ifdef ARTNET_ENABLE
#define _artnet
#endif

#ifndef LAN_INIT_DELAY
#define LAN_INIT_DELAY 500 // ms to wait before starting LAN init
#endif

#define DEFAULT_INC_STEP 5 // Default step for INCREASE/DECREASE commands


#if defined(ARDUINO_ARCH_AVR)
//All options available
#ifdef CONTROLLINO
#define modbusSerial Serial3
    #ifndef AC_Serial
    #define AC_Serial Serial2
    #endif
#else
    #ifndef modbusSerial
    #define modbusSerial Serial2
    #endif

    #ifndef AC_Serial
    #define AC_Serial Serial3
    #endif
#endif
#define dmxin DMXSerial
#define dmxout DmxSimple
#endif

#if defined(__SAM3X8E__)
#ifndef modbusSerial
#define modbusSerial Serial2
#endif

#ifndef AC_Serial
#define AC_Serial Serial3
#endif

#define dmxout DmxDue1
#define dmxin  DmxDue1
#endif

#if defined(NRF5)
//#define modbusSerial Serial1
#undef _dmxin
#undef _dmxout
#undef _modbus
#endif

#if defined(ARDUINO_ARCH_ESP8266)
#undef _dmxin

#ifndef DMX_DISABLE
#define _espdmx
#endif

#ifndef modbusSerial
#define modbusSerial Serial1
#endif

#ifndef AC_Serial
#define AC_Serial Serial1
#endif

#endif

#if defined(ARDUINO_ARCH_ESP32)
#undef _dmxin
#ifndef DMX_DISABLE
#define _espdmx
#endif

#ifndef modbusSerial
#define modbusSerial Serial2
#endif

#ifndef AC_Serial
#define AC_Serial Serial2
#endif

#ifdef ARDUINO_USB_CDC_ON_BOOT
#define debugSerialPort Serial
#endif

#endif

#if defined(ARDUINO_ARCH_STM32)
#ifndef modbusSerial
#define modbusSerial Serial2
#endif

#ifndef AC_Serial
#define AC_Serial Serial3
#endif

#ifndef MODBUS_TX_PIN
#define MODBUS_TX_PIN -1
#endif

// Default STM32F103 UART pins: USART2 PA3/PA2 (MODBUS v1/v2), USART3
// PB11/PB10 (AC Haier, UEXT pins 5/6 on OLIMEXINO-STM32). Override any
// pin with -DMODBUS_UART_RX_PIN=... / -DAC_RX_PIN=... and a matching
// -DmodbusSerial=Serialx / -DAC_Serial=Serialy.
#if MODBUS_UART_RX_PIN < 0
#undef MODBUS_UART_RX_PIN
#define MODBUS_UART_RX_PIN PA3
#endif
#if MODBUS_UART_TX_PIN < 0
#undef MODBUS_UART_TX_PIN
#define MODBUS_UART_TX_PIN PA2
#endif
#if AC_RX_PIN < 0
#undef AC_RX_PIN
#define AC_RX_PIN PB11
#endif
#if AC_TX_PIN < 0
#undef AC_TX_PIN
#define AC_TX_PIN PB10
#endif

// Debug UART: Serial1 defaults to USART1 PA9(TX)/PA10(RX) via core pinmap.
// Override pins/port with -DDEBUG_RX_PIN=... -DDEBUG_TX_PIN=... and
// -DdebugSerialPort=Serialx if needed (then enable ENABLE_HWSERIALx).
#ifndef DEBUG_RX_PIN
#define DEBUG_RX_PIN -1
#endif
#ifndef DEBUG_TX_PIN
#define DEBUG_TX_PIN -1
#endif

inline void configureSerialPins(HardwareSerial &port, int rx, int tx) {
    if (rx >= 0) port.setRx(rx);
    if (tx >= 0) port.setTx(tx);
}
#endif

#ifndef _dmxout
#undef _artnet
#endif

#ifdef WIFI_MANAGER_DISABLE
#ifndef ESP_WIFI_AP
#define ESP_WIFI_AP mywifiap
#endif

#ifndef ESP_WIFI_PWD
#define ESP_WIFI_PWD mywifipass
#endif
#endif

#define DHT_POLL_DELAY_DEFAULT 15000       // Default DHT sensor poll interval (ms)
#define UPTIME_POLL_DELAY_DEFAULT 30000    // Default uptime stats publish interval (ms)

#ifdef ARDUINO_ARCH_STM32F1
#define strncpy_P strncpy
#endif

#ifndef DMX_SMOOTH_DELAY
#define DMX_SMOOTH_DELAY 10 // ms between DMX output smoothing steps
#endif

//#ifdef M5STACK
//#define debugSerial M5.Lcd
//#endif
#ifdef NOSERIAL
    #undef debugSerialPort
#else
    #ifndef debugSerialPort
    #define debugSerialPort Serial
    #endif
#endif

#ifndef Wiz5500
#define W5100_ETHERNET_SHIELD
#else
#define W5500_ETHERNET_SHIELD
#endif


#if defined(ARDUINO_ARCH_AVR)
#define PINS_COUNT NUM_DIGITAL_PINS
#define isAnalogPin(p)  ((p >= 54) && (p<=69))
#endif

#if defined(__SAM3X8E__)
#define isAnalogPin(p)  (g_APinDescription[p].ulPinAttribute & PIN_ATTR_ANALOG) == PIN_ATTR_ANALOG
#endif

#if defined(ARDUINO_ARCH_STM32)
#define PINS_COUNT NUM_DIGITAL_PINS
#define isAnalogPin(p)  ((p >= 44) && (p<=57))
#endif

#if defined(ESP8266)
#define PINS_COUNT NUM_DIGITAL_PINS
#define isAnalogPin(p)  ( p ==17 )
#endif

#if defined(ARDUINO_ARCH_ESP32)
#define PINS_COUNT NUM_DIGITAL_PINS
#define isAnalogPin(p)  ((p ==4) || (p>=12)&& (p<=15) || (p>=25)&& (p<=27)||(p>=32)&& (p<=33) || (p>=37)&& (p<=38))
#endif

#if defined(NRF5)
//#define PINS_COUNT NUM_DIGITAL_PINS
#define isAnalogPin(p)  ((p >= 14) && (p<=21))
#endif

// Minimum free RAM (bytes) required before a heavy operation
#ifdef AVR
#define minimalMemory 200
#else
#define minimalMemory 1200
#endif

// Comma-separated list of GPIO pins protected from raw control
#if not defined PROTECTED_PINS 
#define PROTECTED_PINS
#endif

#if not defined DEFAULT_OTA_USERNAME 
#define DEFAULT_OTA_USERNAME arduino // Default OTA update login
#endif

#if not defined DEFAULT_OTA_PASSWORD 
#define DEFAULT_OTA_PASSWORD password // Default OTA update password
#endif

const short protectedPins[]={PROTECTED_PINS};
#define protectedPinsNum (sizeof(protectedPins)/sizeof(short))

#ifdef CRYPT
// Shared secret used for config encryption
#if not defined SHAREDSECRET
#define SHAREDSECRET "12345678"
#endif

#endif
