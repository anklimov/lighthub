#ifdef LH_CAN_OTA_APP
#include "main.h"
#include "config.h"
#include "lightspot_app.h"
#include "lightspot_f103.h"

extern systemConfig sysConf;
extern volatile int8_t configLocked;

namespace lightspot_app {
using namespace lightspot;

static_assert(LH_CAN_TARGET == target && LH_CONFIG_PAGES == 8, "Unexpected LightSpot profile");
static Authorization permit;
static uint32_t started;

void identify(uint8_t mac[6]) {
    lightspot::identify(mac);
}

static const Record &record() {
    return *reinterpret_cast<const Record *>(meta);
}

static bool send(canDriver &driver, const Frame &out) {
    uint32_t raw;
    if (!lighthub_protocol::encodeCanIdentifier(out.subject, driver.getControllerID(),
                                                out.type, out.response, raw)) return false;
    datagram_t body;
    memcpy(body.data, out.data, out.len);
    return driver.write(raw, &body, out.len);
}

int reboot() {
    if (configLocked || !cleanConf(0)) return 409;
    enableBackup();
    BKP->DR1 = enterBoot;
    __DSB();
    NVIC_SystemReset();
    return 500;
}

bool handle(canDriver &driver, canid_t id, const datagram_t &packet, uint8_t len) {
    if (id.status || !id.deviceId || id.deviceId != driver.getControllerID()) return false;
    if (permit.session && millis() - started > 15000) permit = {};
    if (id.payloadType == OTAFrame) {
        if (id.subjId >= Info && id.subjId <= InfoLast && len == 6 &&
            !memcmp(packet.data, sysConf.mac, 6))
            return send(driver, information(id.subjId, sysConf.mac, Mode::App, &record(),
                                            applicationCapacity()));
        if (id.subjId != Begin || len != 8 || !le16(packet.data) ||
            memcmp(packet.data + 2, sysConf.mac, 6)) return false;
        if (!permit.session) {
            newChallenge(permit, le16(packet.data));
            started = millis();
        }
        return send(driver, permit.session == le16(packet.data) ? permit.challenge() : reply(Nack, 0, Busy));
    }
    if (id.payloadType == auth && permit.session) {
        Frame frame = {id.subjId, auth, len, false, {}};
        memcpy(frame.data, packet.data, len);
        return send(driver, permit.accept(frame, keys(), sysConf.mac));
    }
    if (id.payloadType == sysCmd && !id.subjId && len == 4 && permit.granted &&
        !configLocked && packet.sysCmd == commandType::reboot && !memcmp(packet.sysCmdData, "ota", 3)) {
        permit = {};
        Frame ack = {0, sysCmd, 4, true, {commandType::reboot, 'o', 't', 'a'}};
        if (!send(driver, ack)) return false;
        uint32_t start = millis();
        while ((CAN1->TSR & CAN_TSR_TME) != CAN_TSR_TME && millis() - start < 100) {}
        reboot();
    }
    return false;
}

void poll(canDriver &driver) {
    static uint32_t since = millis();
    static uint8_t loops;
    static bool done;
    static bool stable;
    if (done && stable) return;
    if (loops < 8) { ++loops; return; }
    if (millis() - since < 1500 || configLocked || !(RCC->APB1ENR & RCC_APB1ENR_CAN1EN) ||
        (CAN1->MSR & (CAN_MSR_INAK | CAN_MSR_SLAK))) return;
    if (!done) {
        const Record &r = record();
        if (r.complete != valid || r.attempted != tried) NVIC_SystemReset();
        if (r.accepted != confirmed) {
            if (!confirmApplication()) NVIC_SystemReset();
            if (driver.getControllerID()) {
                Frame ok = {BootOK, OTAFrame, 8, true, {}};
                memcpy(ok.data, r.image.hash, 8);
                send(driver, ok);
            }
        }
        done = true;
    }
    if (millis() - since >= 60000) {
        enableBackup();
        BKP->DR2 = 0;
        stable = true;
    }
}
} // namespace lightspot_app
#endif
