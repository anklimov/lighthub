#pragma once

#include <stdint.h>
#include <string.h>
#include "systemconfigdata.h"

namespace provisioning {

// Opaque revision of the source, not a hash of the mutable JSON tree.
// Keep the existing 32-byte LHC3 field. Never truncate a validator.
inline bool tokenChar(char c) {
    return c > ' ' && c <= '~' && c != '"' && c != '\\';
}

inline bool parseTag(const char *s, flashstr &tag) {
    tag[0] = 0;
    if (!s) return false;
    while (*s == ' ' || *s == '\t') ++s;
    if (s[0] == 'W' && s[1] == '/' && s[2] == '"') s += 2;
    const bool quoted = *s == '"';
    if (quoted) ++s;
    size_t n = 0;
    while (tokenChar(s[n])) {
        if (++n >= sizeof(tag)) return false;
    }
    const char *end = s + n;
    if (quoted && *end++ != '"') return false;
    while (*end == ' ' || *end == '\t') ++end;
    if (*end || !n) return false;
    memcpy(tag, s, n);
    tag[n] = 0;
    return true;
}

// FNV-1a over the original push body. Change indicator, not authentication.
struct PushRevision {
    uint32_t value = 2166136261UL;
    void add(uint8_t byte) { value = (value ^ byte) * 16777619UL; }
    void format(flashstr &tag) const {
        tag[0] = 'p';
        tag[1] = '-';
        for (uint8_t i = 0; i < 8; ++i) {
            uint8_t digit = (value >> (28 - 4 * i)) & 15;
            tag[2 + i] = digit < 10 ? '0' + digit : 'a' + digit - 10;
        }
        tag[10] = 0;
    }
};

inline bool nameChar(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '.' || c == '-';
}

// Keep host[:port][/base] together in the existing LHC3 configURL slot.
// Only unreserved path characters; no credentials, query, fragments or traversal.
inline uint16_t serverPort(const char *s) {
    if (!s || !nameChar(*s) || strlen(s) >= sizeof(flashstr)) return 0;
    while (nameChar(*s)) ++s;
    uint32_t port = 80;
    if (*s == ':') {
        ++s;
        port = 0;
        while (*s >= '0' && *s <= '9') {
            port = port * 10 + (*s++ - '0');
            if (port > 65535) return 0;
        }
        if (!port) return 0;
    }
    while (*s) {
        if (*s++ != '/') return 0;
        const char *part = s;
        while (nameChar(*s) || *s == '_' || *s == '~') ++s;
        if ((s == part && *s) || (s - part == 1 && part[0] == '.') ||
            (s - part == 2 && part[0] == '.' && part[1] == '.')) return 0;
    }
    return port;
}

// Split a validated address in place. Return the base without outer slashes.
// A bare host keeps the legacy /cnf; an explicit trailing / selects the root.
inline const char *splitBase(flashstr &address) {
    char *path = strchr(address, '/');
    if (!path) return "cnf";
    *path++ = 0;
    size_t n = strlen(path);
    if (n && path[n-1] == '/') path[n-1] = 0;
    return path;
}

typedef char ConfigURI[64];

inline bool makeURI(ConfigURI &uri, const char *base, const macAddress &mac,
                    const char *device = nullptr) {
    const size_t n = strlen(base);
    const size_t prefix = 1 + n + (n != 0);
    const size_t file = device ? strlen(device) + sizeof("_config.json") : 17 + sizeof(".config.json");
    if (prefix + file > sizeof(uri)) return false;
    uri[0] = '/';
    memcpy(uri + 1, base, n);
    if (n) uri[1 + n] = '/';
    char *p = uri + prefix;
    if (device) {
        strcpy(p, device);
        strcat(p, "_config.json");
    } else {
        for (uint8_t b : mac) {
            if (p != uri + prefix) *p++ = '-';
            for (int shift = 4; shift >= 0; shift -= 4) {
                uint8_t digit = (b >> shift) & 15;
                *p++ = digit < 10 ? '0' + digit : 'a' + digit - 10;
            }
        }
        strcpy(p, ".config.json");
    }
    return true;
}

} // namespace provisioning
