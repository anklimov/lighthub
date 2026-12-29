#pragma once

#include "../protocol/can_ota.h"
#include <tinycrypt/sha256.h>
#include <uECC.h>

namespace lightspot {

constexpr uint32_t base = 0x08000000, meta = base + 0x3000, app = meta + 1024;
constexpr uint32_t pageSize = 1024, configPages = 8; // keep LH_CONFIG_PAGES in sync
constexpr uint32_t reserveFor(uint32_t physicalPage) {
    // JSON slot plus two LHC3 slots, each rounded to the real erase page.
    return physicalPage ? (configPages + 2) * physicalPage : 0;
}
constexpr uint32_t capacityFor(uint32_t flashBytes, uint32_t physicalPage) {
    constexpr uint32_t offset = app - base;
    return physicalPage && flashBytes > offset + reserveFor(physicalPage)
        ? flashBytes - offset - reserveFor(physicalPage) : 0;
}
constexpr uint16_t target = 1, layout = 1, version = 1;
constexpr uint16_t valid = 0xA315, tried = 0xB426, confirmed = 0xC537, enterBoot = 0x4C48;
using Mode = lighthub_protocol::LookupMode;

struct Keys {
    uint8_t firmware[64], operatorKey[64];
    uint8_t mac[6];  // all FF: derive from MCU
    uint16_t marker;
};
constexpr uint32_t keysAddress = meta - sizeof(Keys);
inline const Keys &keys() { return *reinterpret_cast<const Keys *>(keysAddress); }

struct Manifest {
    uint8_t magic[4], format, suite;
    uint16_t headerSize, board, map, minBoot, key;
    uint32_t address, length, page;
    uint8_t hash[32];
    char build[36];
    uint8_t signature[64];
};
struct Record {
    Manifest image;
    uint16_t complete, attempted, accepted;
};
static_assert(sizeof(Manifest) == 160 && offsetof(Manifest, signature) == 96, "LHFW layout");
static_assert(sizeof(Keys) == 136 && offsetof(Record, accepted) == 164, "Flash layout");

inline Frame information(uint16_t code, const uint8_t mac[6], Mode mode, const Record *record,
                         uint32_t capacity) {
    Frame out = {code, OTAFrame, 8, true, {}};
    using namespace lighthub_protocol;
    if (code == Info) {
        encodeLookupRequest(mac, {target, mode, true}, out.data);
    } else if (code == Info + 1) {
        writeLe32(out.data, app);
        out.data[4] = layout;
        out.data[6] = version;
    } else if (code == Info + 2) {
        writeLe32(out.data, capacity);
        out.data[5] = pageSize >> 8;
        out.data[6] = record && record->accepted == confirmed;
        out.data[7] = record != nullptr;
    } else if (record && code >= Info + 3 && code <= InfoLast) {
        const unsigned offset = 8 * (code - Info - 3);
        // Last four bytes of the final fragment are padding, never signature bytes.
        memcpy(out.data, reinterpret_cast<const uint8_t *>(&record->image) +
               offsetof(Manifest, hash) + offset, offset == 64 ? 4 : 8);
    }
    return out;
}

inline void sha256(const void *data, size_t length, uint8_t digest[32]) {
    tc_sha256_state_struct ctx;
    tc_sha256_init(&ctx);
    tc_sha256_update(&ctx, static_cast<const uint8_t *>(data), length);
    tc_sha256_final(digest, &ctx);
}
inline bool verify(const uint8_t key[64], const uint8_t hash[32], const uint8_t signature[64]) {
    return uECC_verify(key, hash, 32, signature, uECC_secp256r1()) == 1;
}
// The application authorizes only the CLI operation "reboot ota".
struct Authorization {
    uint16_t session;
    uint8_t nonce[8], signature[64];
    uint8_t count;
    bool granted;

    Frame challenge() const {
        Frame out = {Begin, OTAFrame, 8, true, {}};
        memcpy(out.data, nonce, 8);
        return out;
    }
    bool check(const Keys &trust, const uint8_t mac[6]) const {
        uint8_t hash[32];
        tc_sha256_state_struct ctx;
        tc_sha256_init(&ctx);
        tc_sha256_update(&ctx, reinterpret_cast<const uint8_t *>("LHOTA1"), 6);
        tc_sha256_update(&ctx, mac, 6);
        tc_sha256_update(&ctx, reinterpret_cast<const uint8_t *>(&session), 2);
        tc_sha256_update(&ctx, nonce, 8);
        tc_sha256_update(&ctx, reinterpret_cast<const uint8_t *>("reboot ota"), 10);
        tc_sha256_final(hash, &ctx);
        return trust.marker == 0x4C48 && verify(trust.operatorKey, hash, signature);
    }
    Frame accept(const Frame &in, const Keys &trust, const uint8_t mac[6]) {
        if (!session || in.len != 8 || in.subject > count || in.subject >= 8)
            return reply(Nack, session, Order);
        uint8_t *dst = signature + 8 * in.subject;
        if (in.subject == count) {
            memcpy(dst, in.data, 8);
            if (++count == 8) {
                if (!check(trust, mac)) {
                    Frame failure = reply(Nack, session, Denied);
                    session = 0;
                    return failure;
                }
                granted = true;
            }
        } else if (memcmp(dst, in.data, 8)) return reply(Nack, session, Order);
        Frame ack = reply(in.subject, session);
        ack.type = auth;
        ack.len = 2;
        return ack;
    }
};
} // namespace lightspot
