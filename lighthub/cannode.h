#pragma once

#include "../protocol/can_node.h"
#include <stdio.h>

namespace can_node {
inline bool format(char *out, size_t size, const uint8_t mac[6], uint8_t id, const Node &node) {
    using lighthub_protocol::LookupMode;
    const char *mode = node.lookup.mode == LookupMode::App ? "app" :
                       node.lookup.mode == LookupMode::Boot ? "boot" : "recovery";
    char image[67] = "null", version[73] = "null";
    if (node.hasImage) {
        const char digits[] = "0123456789abcdef";
        image[0] = '"';
        for (unsigned i = 0; i < 32; ++i) {
            image[1 + i * 2] = digits[node.hash[i] >> 4];
            image[2 + i * 2] = digits[node.hash[i] & 15];
        }
        image[65] = '"';
        char *p = version;
        *p++ = '"';
        for (char c : node.build) {
            if (!c) break;
            if (c == '"' || c == '\\') *p++ = '\\';
            *p++ = c;
        }
        *p++ = '"';
        *p = 0;
    }
    int n = snprintf(out, size,
        "{\"mac\":\"%02X%02X%02X%02X%02X%02X\",\"id\":%u,\"mode\":\"%s\",\"target\":%u,"
        "\"layout\":%u,\"boot\":%u,\"base\":%lu,\"max\":%lu,\"page_size\":%u,"
        "\"fw\":%s,\"image_id\":%s,\"confirmed\":%s,\"reason\":null}",
        mac[0], mac[1], mac[2], mac[3], mac[4], mac[5], id, mode, node.lookup.target,
        node.layout, node.boot, (unsigned long)node.base, (unsigned long)node.capacity,
        node.page, version, image, node.confirmed ? "true" : "false");
    return n >= 0 && static_cast<size_t>(n) < size;
}
} // namespace can_node
