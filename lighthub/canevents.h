#pragma once

#include <stdio.h>
#include "../protocol/lighthub_protocol.h"

/// Format MQTT `$can` events for Studio without a JSON tree or per-node storage.
namespace can_events {

inline bool formatLookup(char *out, size_t size, const char *mac, bool known, uint8_t id,
                         const lighthub_protocol::LookupInfo *info) {
    int n = snprintf(out, size, "{\"mac\":\"%s\",\"known\":%s", mac, known ? "true" : "false");
    if (n < 0 || static_cast<size_t>(n) >= size) return false;
    size_t used = n;
    if (known && id) {
        n = snprintf(out + used, size - used, ",\"id\":%u", static_cast<unsigned>(id));
        if (n < 0 || static_cast<size_t>(n) >= size - used) return false;
        used += n;
    }
    if (info) {
        using lighthub_protocol::LookupMode;
        const char *mode = info->mode == LookupMode::App ? "app" :
                           info->mode == LookupMode::Boot ? "boot" : "recovery";
        n = snprintf(out + used, size - used, ",\"target\":%u,\"mode\":\"%s\",\"ota_capable\":%s",
                     static_cast<unsigned>(info->target), mode, info->otaCapable ? "true" : "false");
        if (n < 0 || static_cast<size_t>(n) >= size - used) return false;
        used += n;
    }
    if (size - used < 2) return false;
    out[used] = '}';
    out[used + 1] = '\0';
    return true;
}

inline bool formatActivity(char *out, size_t size, uint32_t rawId, const uint8_t *data, size_t len) {
    using namespace lighthub_protocol;
    CanIdentifier id;
    if (!decodeCanIdentifier(rawId, id) || !id.status || !id.device) return false;
    int n;
    if (id.type == payloadType::metric && id.subj == metricType::UpTime && len == 4) {
        n = snprintf(out, size, "{\"id\":%u,\"uptime\":%lu}", static_cast<unsigned>(id.device),
                     static_cast<unsigned long>(readLe32(data)));
    } else if (id.type == payloadType::metric && id.subj == metricType::FreeHeap && len == 4) {
        n = snprintf(out, size, "{\"id\":%u,\"freeheap\":%lu}", static_cast<unsigned>(id.device),
                     static_cast<unsigned long>(readLe32(data)));
    } else if (id.type == payloadType::itemCommand && len == 8 && (id.subj >> 6)) {
        n = snprintf(out, size, "{\"id\":%u,\"status\":%u}", static_cast<unsigned>(id.device),
                     static_cast<unsigned>(id.subj >> 6));
    } else {
        return false;
    }
    return n >= 0 && static_cast<size_t>(n) < size;
}

} // namespace can_events
