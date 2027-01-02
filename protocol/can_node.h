#pragma once

#include "lighthub_protocol.h"

/// Read and validate LightSpot node information for the controller HTTP API.
namespace can_node {
constexpr uint16_t first = 0xFF10, last = first + 11;
constexpr uint32_t minCapacity = 107520, maxCapacity = 490496, pageSize = 1024;

struct Node {
    lighthub_protocol::LookupInfo lookup;
    uint32_t base, capacity;
    uint16_t layout, boot, page;
    bool confirmed, hasImage;
    uint8_t hash[32];
    char build[36];
};

inline uint16_t word(const uint8_t *p) {
    return p[0] | (uint16_t(p[1]) << 8);
}

/// Collect node information and recheck identity so a reboot cannot mix
/// fragments from the application and the bootloader.
template<class Exchange>
int query(const uint8_t mac[6], Node &node, Exchange exchange) {
    uint8_t identity[8], data[8];
    int status = exchange(first, identity);
    if (status != 200) return status;
    if (memcmp(identity, mac, 6)) return 409;
    if (!lighthub_protocol::decodeLookupInfo(identity, 8, node.lookup) ||
        !node.lookup.otaCapable || node.lookup.target != 1) return 422;
    status = exchange(first + 1, data);
    if (status != 200) return status;
    node.base = lighthub_protocol::readLe32(data);
    node.layout = word(data + 4);
    node.boot = word(data + 6);
    status = exchange(first + 2, data);
    if (status != 200) return status;
    node.capacity = lighthub_protocol::readLe32(data);
    node.page = word(data + 4);
    if (node.layout != 1 || !node.boot || node.base != 0x08003400 ||
        node.capacity < minCapacity || node.capacity > maxCapacity ||
        node.capacity % pageSize || node.page != pageSize || data[6] > data[7] || data[7] > 1)
        return 422;
    node.confirmed = data[6];
    node.hasImage = data[7];
    if (node.hasImage) {
        for (unsigned i = 0; i < 9; ++i) {
            status = exchange(first + 3 + i, data);
            if (status != 200) return status;
            if (i < 4) memcpy(node.hash + i * 8, data, 8);
            else memcpy(node.build + (i - 4) * 8, data, i == 8 ? 4 : 8);
        }
        if (!node.build[0] || node.build[35]) return 422;
        bool padding = false;
        for (unsigned char c : node.build) {
            if (!c) padding = true;
            else if (padding || c < 32 || c > 126) return 422;
        }
    }
    status = exchange(first, data);
    if (status != 200) return status;
    if (memcmp(data, mac, 6)) return 409;
    return memcmp(data, identity, 8) ? 503 : 200;
}
} // namespace can_node
