#include "main.h"
#include "config.h"
#include "controllerinfo.h"
#include "provisioning.h"

#ifdef UARTBRIDGE_ENABLE
#include "modules/out_uartbridge.h"
#endif

namespace {

// The CLI shows both (+) and (-). JSON only includes enabled features.
// Keep strings in program memory and never serialize arbitrary build flags.
template<bool json>
void writeBuildOptions(Print &out) {
    auto enabled = [&](const __FlashStringHelper *key, const __FlashStringHelper *label) {
        if (json) {
            out.print(F(",\""));
            out.print(key);
            out.print(F("\":1"));
        } else {
            out.print(F("\n(+)"));
            out.print(label);
        }
    };
    auto disabled = [&](const __FlashStringHelper *label) {
        if (!json) {
            out.print(F("\n(-)"));
            out.print(label);
        }
    };

    if (json) out.print(F(",\"build\":{\"net\":\""));
    else out.print(F("\n(+)"));
#if defined(NOIP)
    out.print(F("NOIP"));
#elif defined(WIFI_ENABLE)
    out.print(F("WiFi"));
#elif defined(Wiz5500)
    out.print(F("WizNet5500"));
#elif defined(Wiz5100)
    out.print(F("Wiznet5100"));
#elif defined(UIPETHERNET)
    out.print(F("UIPEthernet"));
#else
    out.print(F("Wiznet5x00"));
#endif
    if (json) out.print('"');

#ifdef CONTROLLINO
    enabled(F("controllino"), F("CONTROLLINO"));
#endif
#ifndef WATCH_DOG_TICKER_DISABLE
    enabled(F("watchdog"), F("WATCHDOG"));
#else
    disabled(F("WATCHDOG"));
#endif
#ifndef DISABLE_FREERAM_PRINT
    enabled(F("freeram"), F("FreeRam printing"));
#else
    disabled(F("FreeRam printing"));
#endif
#ifndef DMX_DISABLE
    enabled(F("dmx"), F("DMX"));
#ifdef FASTLED
    enabled(F("fastled"), F("FASTLED"));
#else
    enabled(F("adafruit_led"), F("ADAFRUIT LED"));
#endif
#else
    disabled(F("DMX"));
#endif
#ifdef _modbus
    enabled(F("modbus"), F("MODBUS " QUOTE(MODBUS_SERIAL_PARAM) " at " QUOTE(modbusSerial)
                           " speed:" QUOTE(MODBUS_SERIAL_BAUD)));
    if (json) {
        out.print(F(",\"mb_uart\":\"" QUOTE(modbusSerial) "\",\"mb_mode\":\""
                    QUOTE(MODBUS_SERIAL_PARAM) "\",\"mb_baud\":"));
        out.print((unsigned long)MODBUS_SERIAL_BAUD);
    }
#else
    disabled(F("MODBUS"));
#endif
#ifdef IPMODBUS
    enabled(F("ipmodbus"), F("IPMODBUS"));
#else
    disabled(F("IPMODBUS"));
#endif
#ifndef OWIRE_DISABLE
    enabled(F("owire"), F("OWIRE"));
#ifdef USE_1W_PIN
    disabled(F("DS2482-100 USE_1W_PIN=" QUOTE(USE_1W_PIN)));
    if (json) {
        out.print(F(",\"ow_pin\":"));
        out.print((int)USE_1W_PIN);
    }
#else
    enabled(F("ds2482"), F("DS2482-100"));
#endif
#else
    disabled(F("OWIRE"));
#endif
#ifndef DHT_DISABLE
    enabled(F("dht"), F("DHT"));
#else
    disabled(F("DHT"));
#endif
#ifndef COUNTER_DISABLE
    enabled(F("counter"), F("COUNTER"));
#else
    disabled(F("COUNTER"));
#endif
#ifdef SD_CARD_INSERTED
    enabled(F("sdcard"), F("SDCARD"));
#endif
#ifdef RESET_PIN
    if (json) {
        out.print(F(",\"reset_pin\":"));
        out.print((int)RESET_PIN);
    } else out.print(F("\n(+)HARDRESET on pin=" QUOTE(RESET_PIN)));
#else
    disabled(F("HARDRESET, using soft"));
#endif
#ifdef RESTART_LAN_ON_MQTT_ERRORS
    enabled(F("mqtt_restart_lan"), F("RESTART_LAN_ON_MQTT_ERRORS"));
#else
    disabled(F("RESTART_LAN_ON_MQTT_ERRORS"));
#endif
#ifndef CSSHDC_DISABLE
    enabled(F("ccs811_hdc1080"), F("CCS811 & HDC1080"));
#else
    disabled(F("CCS811 & HDC1080"));
#endif
#ifndef AC_DISABLE
    enabled(F("haier"), F("AC HAIER on " QUOTE(AC_Serial)));
    if (json) out.print(F(",\"ac_uart\":\"" QUOTE(AC_Serial) "\""));
#else
    disabled(F("AC HAIER"));
#endif
#ifndef MOTOR_DISABLE
    enabled(F("motor"), F("MOTOR CTR"));
#else
    disabled(F("MOTOR CTR"));
#endif
#ifndef SPILED_DISABLE
    enabled(F("spiled"), F("SPI LED"));
#else
    disabled(F("SPI LED"));
#endif
#ifdef OTA_ENABLE
    enabled(F("ota"), F("OTA"));
    if (json) {
        out.print(F(",\"ota_port\":"));
        out.print((unsigned int)OTA_PORT);
    }
#else
    disabled(F("OTA"));
#endif
#ifdef ARTNET_ENABLE
    enabled(F("artnet"), F("ARTNET"));
#else
    disabled(F("ARTNET"));
#endif
#ifdef MCP23017
    enabled(F("mcp23017"), F("MCP23017"));
#else
    disabled(F("MCP23017"));
#endif
#ifndef PID_DISABLE
    enabled(F("pid"), F("PID"));
#else
    disabled(F("PID"));
#endif
#ifdef SYSLOG_ENABLE
    enabled(F("syslog"), F("SYSLOG"));
#else
    disabled(F("SYSLOG"));
#endif
#ifdef UARTBRIDGE_ENABLE
    enabled(F("uartbridge"), F("UARTBRIDGE " QUOTE(MODULE_UATRBRIDGE_UARTA) "<=>" QUOTE(MODULE_UATRBRIDGE_UARTB)));
    if (json) out.print(F(",\"bridge_ports\":[\"" QUOTE(MODULE_UATRBRIDGE_UARTA)
                          "\",\"" QUOTE(MODULE_UATRBRIDGE_UARTB) "\"]"));
#else
    disabled(F("UARTBRIDGE"));
#endif
#ifdef MDNS_ENABLE
    enabled(F("mdns"), F("MDNS"));
#else
    disabled(F("MDNS"));
#endif
#ifndef RELAY_DISABLE
    enabled(F("pwm_relay"), F("PWM_RELAY"));
#else
    disabled(F("PWM_RELAY"));
#endif
#ifndef MULTIVENT_DISABLE
    enabled(F("multivent"), F("MULTIVENT"));
#else
    disabled(F("MULTIVENT"));
#endif
#ifdef HUMIDIFIER_ENABLE
    enabled(F("humidifier"), F("HUMIDIFIER"));
#endif
#ifdef NOSERIAL
    enabled(F("noserial"), F("NOSERIAL"));
#endif
#ifdef ELEVATOR_ENABLE
    enabled(F("elevator"), F("ELEVATOR"));
#endif
#ifdef MERCURY_ENABLE
    enabled(F("mercury"), F("MERCURY"));
#else
    disabled(F("MERCURY"));
#endif
#ifdef SPRINKLER_ENABLE
    enabled(F("sprinkler"), F("SPRINKLER"));
#else
    disabled(F("SPRINKLER"));
#endif
#ifdef CANDRV
    enabled(F("can"), F("CAN"));
#else
    disabled(F("CAN"));
#endif
#ifdef PULSEPIN12
    enabled(F("pulse12"), F("PULSE on PIN12"));
#else
    disabled(F("PULSE on PIN12"));
#endif
#ifdef CRYPT
    enabled(F("crypt"), F("CRYPT"));
#else
    disabled(F("CRYPT"));
#endif
#ifdef ROTARYENCODER
    enabled(F("rotary"), F("ROTARYENCODER"));
#endif
#ifdef NO_HOMIE
    enabled(F("no_homie"), F("NO_HOMIE"));
#endif
    if (json) {
        out.print(F(",\"protected\":["));
        bool first = true;
        for (short pin : protectedPins) {
            if (!first) out.print(',');
            out.print(pin);
            first = false;
        }
        out.print(F("]}"));
    }
}

#ifndef NOIP
// Coalesce Print::print(F(...)) writes on Ethernet without building a JSON tree.
class InfoStream : public Print {
    Print &client;
    uint8_t buf[48];
    uint8_t used = 0;
public:
    explicit InfoStream(Print &c) : client(c) {}
    size_t write(uint8_t c) override {
        if (getWriteError()) return 0;
        buf[used++] = c;
        if (used == sizeof(buf)) flush();
        return 1;
    }
    void flush() {
        if (used && client.write(buf, used) != used) setWriteError();
        used = 0;
    }
};

const __FlashStringHelper *mpuName() {
#if defined(__SAM3X8E__)
    return F("due");
#elif defined(__AVR_ATmega2560__)
    return F("mega2560");
#elif defined(CONFIG_IDF_TARGET_ESP32C3)
    return F("esp32-c3");
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
    return F("esp32-s3");
#elif defined(CONFIG_IDF_TARGET_ESP32S2)
    return F("esp32-s2");
#elif defined(ARDUINO_ARCH_ESP32)
    return F("esp32");
#elif defined(ARDUINO_ARCH_ESP8266)
    return F("esp8266");
#elif defined(ARDUINO_ARCH_STM32)
    return F("stm32");
#elif defined(NRF5)
    return F("nrf5");
#else
    return F("unknown");
#endif
}

class InfoLength : public Print {
public:
    unsigned int bytes = 0;
    size_t write(uint8_t) override { ++bytes; return 1; }
};
#endif
} // namespace

void printBuildOptions(Print &out) {
    writeBuildOptions<false>(out);
}

#ifndef NOIP
extern systemConfig sysConf;
extern volatile bool configLoaded;
#ifdef CANDRV
extern canDriver LHCAN;
#endif
#ifdef SYSLOG_ENABLE
extern volatile bool syslogInitialized;
extern uint32_t silentTS;
#endif

// Snapshot flash fields once: MQTT requires an exact byte count before writing.
struct ControllerInfo {
    flashstr savedTag = {};
    flashstr server;
    const char *base;
    systemConfigFlags flags;
    uint8_t addresses[16];
    bool networkValid;
    uint8_t serialLevel = serialDebugLevel;
    uint8_t udpLevel = udpDebugLevel;
#ifdef CANDRV
    uint8_t canAddr = LHCAN.getControllerID();
#endif
#ifdef SYSLOG_ENABLE
    bool udpReady = syslogInitialized;
    bool udpPaused = silentTS != 0;
#endif

    ControllerInfo() : flags(sysConf.getConfigFlags()) {
        networkValid = sysConf.readNetwork(addresses);
        if (sysConf.stored == StoredConfig::Present ||
            (sysConf.stored == StoredConfig::Invalid && sysConf.parseOffset))
            sysConf.readETAG(savedTag);
        if (sysConf.readPortal(server)) base = provisioning::splitBase(server);
        else {
            server[0] = 0;
            base = "";
        }
    }
    void printTo(Print &out) const;
};

void ControllerInfo::printTo(Print &out) const {
    out.print(F("{\"api\":1,\"mpu\":\""));
    out.print(mpuName());
    out.print(F("\",\"mac\":\""));
    for (uint8_t b : sysConf.mac) {
        if (b < 16) out.print('0');
        out.print(b, HEX);
    }
    out.print(F("\",\"fw\":\"" QUOTE(PIO_SRC_REV) "\",\"max\":"));
    out.print(configCapacity());
    out.print(F(",\"stored\":\""));
    switch (sysConf.stored) {
        case StoredConfig::Present: out.print(F("present")); break;
        case StoredConfig::Absent:  out.print(F("absent")); break;
        case StoredConfig::Invalid: out.print(F("invalid")); break;
        default: out.print(F("unknown"));
    }
    out.print(F("\",\"saved_etag\":\""));
    out.print(savedTag);
    out.print('"');
    if (sysConf.stored == StoredConfig::Invalid && sysConf.parseOffset) {
        out.print(F(",\"parse_offset\":"));
        out.print(sysConf.parseOffset);
    }
    out.print(F(",\"active\":"));
    out.print(configLoaded ? 1 : 0);
    out.print(F(",\"etag\":\""));
    if (configLoaded) out.print(sysConf.activeETAG());
    out.print(F("\",\"busy\":"));
    out.print(!(lanStatus == AWAITING_CONFIG || lanStatus == OPERATION ||
                lanStatus == OPERATION_NO_MQTT || lanStatus == RETAINING_COLLECTING ||
                lanStatus == IP_READY_CONFIG_LOADED_CONNECTING_TO_BROKER));
    out.print(F(",\"get\":"));
    out.print(!flags.notGetConfigFromHTTP);
    out.print(F(",\"save\":"));
    out.print(!flags.notSaveSuccedConfig);
    out.print(F(",\"server\":\""));
    out.print(server);
    out.print(F("\",\"uri\":\"/"));
    out.print(base);
    out.print('"');
    out.print(F(",\"log\":{\"serial\":"));
    out.print(serialLevel);
    out.print(F(",\"udp\":"));
    out.print(udpLevel);
#ifdef SYSLOG_ENABLE
    out.print(F(",\"ready\":"));
    out.print(udpReady);
    out.print(F(",\"paused\":"));
    out.print(udpPaused);
#endif
    out.print('}');
    if (networkValid) {
        out.print(F(",\"network\":{\"dhcp_fallback\":"));
        out.print(flags.dhcpFallback);
        for (uint8_t offset = 0; offset < sizeof(addresses); offset += 4) {
            out.print(offset == 0 ? F(",\"ip\":\"") : offset == 4 ? F(",\"dns\":\"") :
                      offset == 8 ? F(",\"gw\":\"") : F(",\"mask\":\""));
            for (uint8_t i = 0; i < 4; ++i) {
                if (i) out.print('.');
                out.print(addresses[offset + i]);
            }
            out.print('"');
        }
        out.print('}');
    }
#if defined(W5500_CS_PIN) && !defined(WIFI_ENABLE)
    out.print(F(",\"cs\":"));
    out.print((int)W5500_CS_PIN);
#endif
#ifdef CANDRV
    out.print(F(",\"can\":1,\"can_events\":1"));
#ifdef OTA_ENABLE
    out.print(F(",\"can_node\":1,\"can_ota\":1"));
#endif
    if (canAddr) {
        out.print(F(",\"can_addr\":"));
        out.print(canAddr);
    }
#endif
#ifdef SYSLOG_ENABLE
    out.print(F(",\"syslog\":1"));
#endif
    writeBuildOptions<true>(out);
    out.print('}');
}

void writeControllerInfo(Print &client) {
    InfoStream out(client);
    ControllerInfo().printTo(out);
    out.flush();
}

bool publishControllerInfo(PubSubClient &mqtt) {
    char topic[MQTT_TOPIC_LENGTH + 1];
    if (!setTopic(topic, sizeof(topic), T_DEV)) return false;
    const size_t prefix = strlen(topic);
    if (!prefix || prefix + sizeof(info_P) > sizeof(topic)) return false;
    char ip[16];
    strcpy_P(topic + prefix, ip_P);
    _inet_ntoa_r(Ethernet.localIP(), ip, sizeof(ip));
    if (!mqtt.publish(topic, ip, true)) return false;

    strcpy_P(topic + prefix, info_P);
    ControllerInfo info;
    InfoLength length;
    info.printTo(length);
    if (!mqtt.beginPublish(topic, length.bytes, true)) return false;
    InfoStream out(mqtt);
    info.printTo(out);
    out.flush();
    return !out.getWriteError() && mqtt.endPublish();
}
#endif
