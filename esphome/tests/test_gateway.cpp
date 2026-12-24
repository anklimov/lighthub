#include <cassert>
#include <cstdio>
#include "lighthub_entity.h"

using namespace esphome;
using namespace esphome::lighthub;

struct Relay : LighthubItemListener {
  bool state{false};
  int updates{0};
  bool handle_status(const StatusEvent &event) override {
    if (!command_to_bool(event.command, state))
      return false;
    ++updates;
    return true;
  }
};

int main() {
  canbus::Canbus bus;
  LighthubComponent hub;
  hub.set_canbus(&bus);
  hub.set_status_timeout_ms(1000);
  hub.setup();
  Relay relay;
  relay.set_parent(&hub);
  relay.set_controller_id(21);
  relay.set_item_id(1);
  relay.setup_binding();

  // No accidental broadcasts or truncation of templated targets/addresses.
  assert(!hub.request_capabilities(0));
  assert(!hub.send_command(277, 1, 63, 1, 1, 0, 0));
  assert(!hub.send_command(21, 65537, 63, 1, 1, 0, 0));
  assert(!hub.send_command(21, 1, 63, 1, 1, STORAGE_STRING, 0));
  assert(!hub.send_item_query(21, 1, 63, 0));
  assert(bus.sent.empty());
  assert(hub.request_capabilities(21));
  assert(bus.sent.back().can_id == 0x0A150000 && bus.sent.back().can_data_length_code == 1);
  assert(bus.sent.back().use_extended_id && !bus.sent.back().remote_transmission_request);
  assert(bus.sent.back().data[0] == 0);

  bus.receive({0x1A150000, true, false, 8, {1, 1, 63, 0, 0, 0, 1, 0}});
  bus.receive({0x1A150000, true, true, 8, {1, 1, 63}});
  hub.loop();
  assert(!hub.send_item_query(21, 1, 63, 0));
  bus.receive({0x1A150000, true, false, 8, {1, 1, 2}});
  hub.loop();
  assert(!hub.send_item_query(21, 1, 63, 0));
  bus.receive({0x1A150000, true, false, 8, {1, 1, 63}});
  hub.loop();
  assert(hub.send_item_query(21, 1, 63, 0));
  assert(bus.sent.back().can_id == 0x0915007F && bus.sent.back().data[0] == 0);
  assert(hub.send_command(21, 1, 63, 1, COMMAND_ON, 0, 0));
  assert(bus.sent.back().can_id == 0x0115007F);
  bus.receive(bus.sent.back());  // command echo is not a status
  bus.receive({0x1115007F, true, false, 7, {1}});
  bus.receive({0x1116007F, true, false, 8, {1}});
  hub.loop();
  assert(!relay.has_fresh_status() && relay.updates == 0);

  bus.receive({0x1115007F, true, false, 8, {1}});
  hub.loop();
  assert(relay.has_fresh_status() && relay.state);
  now_ms = 1001;
  bus.receive({0x1115007F, true, false, 8, {0, 6, 2}});
  hub.loop();
  assert(!relay.has_fresh_status());  // numeric-only report cannot renew the relay
  bus.receive({0x1115007F, true, false, 8, {1}});
  hub.loop();
  assert(relay.has_fresh_status() && relay.updates == 2);

  hub.set_controller_id(12);
  bus.receive({0x0A0C0001, true, false, 1, {0}});
  bus.receive({0x0A0D0000, true, false, 1, {0}});
  hub.loop();
  assert(bus.sent.size() == 3);
  bus.receive({0x0A0C0000, true, false, 1, {0}});
  hub.loop();
  assert(bus.sent.back().can_id == 0x1A0C0000 && bus.sent.back().data[2] == CAP_UPTIME);
  bus.result = canbus::ERROR_FAIL;
  assert(!hub.send_command(21, 1, 63, 1, COMMAND_OFF, 0, 0));
  assert(hub.get_counters().tx_errors == 1 && relay.state);
  std::puts("PASS: LightHub gateway with simulated CAN and clock");
}
