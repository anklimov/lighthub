#pragma once

#include "can_node.h"

namespace lightspot {
enum Control : uint16_t {
    Begin = 0xFF00, Page, PageOK, Status, Finish, Abort, Nack, BootOK,
    Info = can_node::first, InfoLast = can_node::last
};
enum Error : uint8_t { Busy = 1, Order, Invalid, Denied, FlashError, PageCRC, ImageError };

struct Frame {
    uint16_t subject;
    uint8_t type, len;
    bool response;
    uint8_t data[8];
};
inline uint16_t le16(const uint8_t *p) { return can_node::word(p); }
inline Frame reply(uint16_t code, uint16_t session, uint16_t value = 0) {
    return {code, OTAFrame, 4, true, {uint8_t(session), uint8_t(session >> 8),
                                     uint8_t(value), uint8_t(value >> 8)}};
}
} // namespace lightspot
