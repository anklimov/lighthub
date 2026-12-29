#pragma once
#ifdef LH_CAN_OTA_APP
#include "candriver.h"

namespace lightspot_app {
void identify(uint8_t mac[6]);
void poll(canDriver &driver);
bool handle(canDriver &driver, canid_t id, const datagram_t &packet, uint8_t len);
int reboot();
}
#endif
