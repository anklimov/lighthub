#pragma once

// Included by main.cpp after the concrete network client and ArduinoOTA.
#include "cannode.h"

// Link only against the build-local ArduinoOTA adapter that supports
// deferred responses (tools/can_ota_build.py).
extern void lightHubDeferredHttpV1();

/// Master-side HTTP handlers for CAN node inspection and LightSpot application uploads.
namespace can_http {
using namespace lightspot;
using Mode = lighthub_protocol::LookupMode;
using Socket = decltype(ethClient);

struct Job {
    uint8_t mac[6], id;
    char name[17];
    uint16_t session;
    uint32_t started;
    bool app, proved;
    uint8_t signature[64];
};
static Job job;
static Socket socket;
static Upload upload;
static bool active, busy;
static uint32_t lastProbe, reported;
static Upload::Phase previous;

inline bool parseMac(const char *text, uint8_t *mac) {
    bool invalid = false;
    for (unsigned i = 0; i < 6; ++i) {
        uint8_t hi = HEX2DEC(text[i * 2], &invalid);
        uint8_t lo = HEX2DEC(text[i * 2 + 1], &invalid);
        mac[i] = (hi << 4) | lo;
    }
    return !invalid;
}

inline int inspect(uint8_t *mac, uint8_t id, can_node::Node &node) {
    const uint32_t start = millis();
    return can_node::query(mac, node, [&](uint16_t subject, uint8_t *data) {
        if (millis() - start >= 800) return 504;
        return LHCAN.readNodeFragment(mac, id, subject, data);
    });
}

inline void respond(Client &client, int code, const char *body) {
    // ArduinoOTA's normal response helper drains the request, which could
    // block for an entire upload after an early error.
    client.print(F("HTTP/1.1 "));
    client.print(code);
    client.println(code == 200 ? F(" OK") : F(" Error"));
    client.println(F("Connection: close\r\nContent-Type: application/json\r\nCache-Control: no-store\r\n"));
    if (code == 200) client.print(body);
    else {
        client.print(F("{\"error\":\""));
        client.print(body);
        client.print(F("\"}"));
    }
}

inline const char *message(int code) {
    return code == 400 ? "bad_request" : code == 404 ? "unmapped" :
           code == 409 ? "address_conflict" : code == 413 ? "size" :
           code == 422 ? "unsupported" : code == 504 ? "no_reply" : "unavailable";
}

inline int challenge(Job &next, char *body) {
    can_node::Node node = {};
    int status = inspect(next.mac, next.id, node);
    if (status != 200) return status;
    next.app = node.lookup.mode == Mode::App;
    Frame begin = reply(Begin, next.session);
    begin.response = false;
    begin.len = 8;
    memcpy(begin.data + 2, next.mac, 6);
    uint8_t nonce[8];
    next.started = millis();
    status = LHCAN.exchangeOta(next.id, begin, next.session, nonce);
    if (status != 200) return status;
    job = next;
    char hex[17];
    SetBytes(nonce, 8, hex);
    snprintf(body, 384, "{\"job\":\"%s\",\"id\":%u,\"action\":\"%s\",\"nonce\":\"%s\"}",
             job.name, job.id, job.app ? "enter" : "install", hex);
    return 200;
}

inline int enter() {
    LHCAN.publishProgress(job.name, job.id, "entering", 0);
    uint8_t ack[8];
    for (uint16_t i = 0; i < 8; ++i) {
        Frame frame = {i, auth, 8, false, {}};
        memcpy(frame.data, job.signature + i * 8, 8);
        int status = LHCAN.exchangeOta(job.id, frame, job.session, ack);
        if (status != 200) return status;
    }
    Frame reboot = {0, sysCmd, 4, false, {commandType::reboot, 'o', 't', 'a'}};
    int status = LHCAN.exchangeOta(job.id, reboot, job.session, ack);
    if (status == 200 && memcmp(ack, reboot.data, 4)) return 503;
    return status;
}

inline int handle(Client &client, const char *path, uint8_t method, long size,
                  char (&body)[384], const char *&error) {
    bool node = !strncmp(path, "node/", 5);
    bool begin = !strncmp(path, "begin/", 6);
    bool proof = !strncmp(path, "proof/", 6);
    bool ota = !strncmp(path, "ota/", 4);
    if (!(node || begin || proof || ota) || method != (node ? HTTP_GET : HTTP_POST)) return 400;
    const char *text = strchr(path, '/') + 1;
    Job next = {};
    if (strlen(text) != (node ? 12u : 29u) || !parseMac(text, next.mac)) return 400;
    int status = LHCAN.resolveNode(next.mac, next.id);
    if (status != 200) return status;
    if (node) {
        can_node::Node info = {};
        status = inspect(next.mac, next.id, info);
        if (status != 200) return status;
        return can_node::format(body, sizeof body, next.mac, next.id, info) ? 200 : 500;
    }
    if (text[12] != '/' || strspn(text + 13, "0123456789abcdef") != 16 || size < 0) return 400;
    memcpy(next.name, text + 13, 16);
    if (job.session && millis() - job.started >= 14000) job = {};
    if (begin) {
        if (job.session) { error = "busy"; return 409; }
        uint8_t sid[2];
        if (size != 2 || client.readBytes(sid, 2) != 2 || !le16(sid)) return 400;
        next.session = le16(sid);
        status = challenge(next, body);
        if (status == 409) error = "busy";
        return status;
    }
    if (!job.session || job.id != next.id || memcmp(job.mac, next.mac, 6) ||
        strcmp(job.name, next.name) || job.proved != ota) {
        error = "session";
        return 409;
    }
    if (proof) {
        if (size != 64 || client.readBytes(job.signature, 64) != 64) return 400;
        if (job.app) {
            status = enter();
            job = {};
            if (status == 422) error = "denied";
            strcpy(body, "{\"stage\":\"entering\"}");
            return status;
        }
        job.proved = true;
        strcpy(body, "{\"stage\":\"pending_manifest\"}");
        return 200;
    }
    constexpr long maxPackage = 160 + can_node::maxCapacity +
        4 * ((can_node::maxCapacity + can_node::pageSize - 1) / can_node::pageSize);
    if (size > maxPackage) return 413;
    if (size < 172) return 400;
    lightHubDeferredHttpV1();
    socket = static_cast<Socket &>(client);
    upload.start(job.session, size, job.signature, millis());
    LHCAN.setUpload(job.id, &upload);
    active = true;
    reported = 0;
    previous = Upload::Header;
    LHCAN.publishProgress(job.name, job.id, "manifest", 0);
    return 2;
}

inline int request(Client &client, const char *path, uint8_t method, long size) {
    if (busy || active || configLocked) {
        respond(client, 409, "busy");
        return 1;
    }
    busy = true;
    ++configLocked;
    char body[384];
    const char *error = nullptr;
    int code = handle(client, path, method, size, body, error);
    if (code != 2) {
        --configLocked;
        respond(client, code, code == 200 ? body : error ? error : message(code));
    }
    busy = false;
    return code == 2 ? 2 : 1;
}

inline void end(int status, const char *body) {
    LHCAN.setUpload(0, nullptr);
    if (status != 200 && upload.phase != Upload::Trial) {
        Frame abort = reply(Abort, job.session);
        abort.len = 2;
        abort.response = false;
        LHCAN.sendOta(job.id, abort);
    }
    LHCAN.publishProgress(job.name, job.id, status == 200 ? "done" : "failed", upload.verified);
    if (socket.connected()) respond(socket, status, body);
    socket.stop();
    job = {};
    active = false;
    --configLocked;
}

inline void step() {
    uint32_t now = millis();
    if (!socket.available() && !socket.connected()) return end(503, "disconnected");
    upload.tick(now, [](uint8_t *p, unsigned n) -> unsigned {
        int available = socket.available();
        if (available <= 0) return 0;
        int count = socket.read(p, unsigned(available) < n ? unsigned(available) : n);
        return count > 0 ? unsigned(count) : 0;
    }, [](const Frame &f) { LHCAN.sendOta(job.id, f); });
    if (upload.phase == Upload::Failed) {
        int status = !strcmp(upload.error, "timeout") ? 504 : !strcmp(upload.error, "flash") ? 503 : 422;
        return end(status, upload.error);
    }
    if (reported != upload.verified || (previous == Upload::Authorizing && upload.phase == Upload::CRC)) {
        reported = upload.verified;
        LHCAN.publishProgress(job.name, job.id, "writing", reported);
    }
    if (previous != upload.phase && upload.phase == Upload::Verifying)
        LHCAN.publishProgress(job.name, job.id, "verifying", reported);
    if (previous != upload.phase && upload.phase == Upload::Trial) {
        LHCAN.publishProgress(job.name, job.id, "trial", reported);
        lastProbe = now;
    }
    previous = upload.phase;
    if (upload.phase != Upload::Trial) return;
    if (now - upload.lastProgress >= 30000) return end(504, "unconfirmed");
    if (now - lastProbe < 1500) return;
    lastProbe = now;
    can_node::Node node = {};
    if (inspect(job.mac, job.id, node) != 200 || node.lookup.mode != Mode::App ||
        !node.confirmed || !node.hasImage || memcmp(node.hash, upload.header + 28, 32)) return;
    char mac[13], hash[65], body[208];
    SetBytes(job.mac, 6, mac);
    SetBytes(node.hash, 32, hash);
    for (unsigned i = 0; i < 64; ++i) hash[i] = tolower(hash[i]);
    snprintf(body, sizeof body, "{\"job\":\"%s\",\"mac\":\"%s\",\"id\":%u,\"image_id\":\"%s\","
             "\"stage\":\"done\",\"verified_bytes\":%lu}", job.name, mac, job.id, hash, (unsigned long)reported);
    end(200, body);
}

inline void poll(bool listen) {
    if (busy) return;
    if (active) {
        busy = true;
        step();
        busy = false;
    } else if (listen) ArduinoOTA.poll();
}
} // namespace can_http
