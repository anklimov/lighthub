#include <cassert>
#include <cstdio>
#include "lighthub.h"

using namespace esphome;
using namespace esphome::lighthub;
using Link = packet_interface::PacketInterface;
using Bytes = std::vector<uint8_t>;

static const Bytes TOGGLE{'L','H',1,0,0x3F,0x1C,13,1,8,1,4,0,1,0,0,0,0,0};
static const Bytes REPORT{'L','H',1,0,0x3F,0x1C,13,0x11,8,0,1,0,0,0,0,0,0,0};
static const Bytes LOOKUP{'L','H',1,0,0,0,0,2,8,1,2,3,4,5,6,7,2,0x10};
static const Bytes REPLY{'L','H',1,0,0xCD,0xAB,32,0x12,6,0,2,3,4,5,6,7};

static void codec() {
  Frame f;
  uint8_t encoded[MAX_ENVELOPE];
  for (auto v : {TOGGLE, REPORT, LOOKUP, REPLY, Bytes{'L','H',1,1,0xFF,0,12,1,8,1}}) {
    assert(decode_envelope(v.data(), v.size(), f));
    assert(f.data_len == (f.rtr ? 0 : f.dlc));
    assert(encode_envelope(f, encoded) == v.size());
    assert(!memcmp(v.data(), encoded, v.size()));
    assert(!decode_envelope(v.data(), v.size() - 1, f));
  }
  for (auto index : {0, 1, 2, 3, 7, 8, 9}) {
    auto invalid = TOGGLE;
    invalid[index] = 0xff;
    assert(!decode_envelope(invalid.data(), invalid.size(), f));
  }
}

int main() {
  codec();
  LighthubComponent hub;
  Link a;
  int reports = 0;
  hub.add_status_callback([&](StatusEvent) { ++reports; });
  hub.monitor_device(13, 0, 90000);
#ifdef LIGHTHUB_RADIO_ONLY
  hub.set_controller_id(32);
  hub.set_discovery_mac(0x020304050607ULL);
  hub.add_radio_peer(&a, 31, 0, {13}, {13}, true, false);
  hub.setup();
  assert(!hub.route_available(13));
  a.session(true);
  hub.loop();
  assert(a.sent.size() == 1 && a.sent.front() == LOOKUP);
  a.receive(REPLY);
  a.receive(REPORT);
  hub.loop();
  hub.loop();
  assert(hub.assignment_confirmed() && hub.config_crc() == 0xABCD);
  assert(reports == 1 && hub.device_online(13));
  assert(!hub.send_command(14, 112, 63, 1, 4, 0, 0));
  assert(hub.send_command(13, 112, 63, 1, 4, 0, 0));
  assert(a.sent.size() == 2 && a.sent.back() == TOGGLE);
  a.receive(REPORT);
  a.session(false);
  hub.loop();
  assert(!hub.device_online(13) && reports == 1 && !hub.assignment_confirmed());
  a.session(true);
  hub.loop();
  assert(a.sent.size() == 3 && a.sent.back() == LOOKUP);
#else
  canbus::Canbus bus;
  Link b;
  hub.set_controller_id(31);
  hub.set_canbus(&bus);
  hub.monitor_device(32, 0, 90000);
  hub.add_radio_peer(&a, 32, 0x020304050607ULL, {13}, {13}, true, true);
  hub.add_radio_peer(&b, 33, 0, {}, {13}, false, false);
  hub.setup();
  a.session(true);
  b.session(true);
  hub.loop();
  a.receive(TOGGLE);
  a.receive(TOGGLE);
  b.receive(TOGGLE);
  hub.loop();
  hub.loop();
  assert(bus.sent.size() == 2 && bus.sent[0].can_id == 0x010D1C3F && bus.sent[1].data[0] == 4);
  assert(a.sent.empty() && b.sent.empty());
  for (auto target : {0, 14, 33}) {
    auto wrong = TOGGLE;
    wrong[6] = target;
    a.receive(wrong);
    hub.loop();
  }
  for (auto type : {3, 4, 5, 7, 8, 15, 0x11}) {
    auto wrong = TOGGLE;
    wrong[7] = type;
    a.receive(wrong);
    hub.loop();
  }
  auto expired = TOGGLE;
  expired[9] = 0;
  a.receive(expired);
  a.receive(TOGGLE);
  hub.loop();
  now_ms += 251;
  hub.loop();
  assert(bus.sent.size() == 2 && reports == 0 && hub.get_counters().expired == 1);
  bus.receive({0x110D1C3F, true, false, 8, {1}});
  hub.loop();
  assert(a.sent.back() == REPORT && b.sent.back() == REPORT && reports == 1);
  bus.receive({0x01201C3F, true, false, 8, {4,0,1}});
  hub.loop();
  auto down = TOGGLE;
  down[6] = 32;
  down[9] = 0;
  assert(a.sent.back() == down && b.sent.size() == 1);
  auto source = REPORT;
  source[6] = 32;
  source[9] = 1;
  a.receive(source);
  hub.loop();
  assert(bus.sent.size() == 3 && bus.sent.back().can_id == 0x11201C3F && reports == 2);
  assert(b.sent.size() == 1 && a.sent.size() == 2);
  assert(hub.send_command(32, 112, 63, 1, 4, 0, 0));
  assert(bus.sent.size() == 3 && a.sent.back()[9] == 1);
  a.capacity = 0;
  assert(!hub.send_command(32, 112, 63, 1, 4, 0, 0));
  a.capacity = 4;
  for (int i = 0; i < 5; ++i)
    a.receive(TOGGLE);
  assert(hub.get_counters().rx_queue_dropped == 1);
  a.session(false);
  hub.loop();
  assert(!hub.route_available(32) && !hub.device_online(32));
  assert(!hub.send_command(32, 112, 63, 1, 4, 0, 0));
  assert(bus.sent.size() == 3);  // no CAN fallback
  a.session(true);
  hub.loop();
  b.receive(LOOKUP);
  a.receive(LOOKUP);
  hub.loop();
  assert(bus.sent.size() == 4 && bus.sent.back().can_id == 0x02000000);
  const canbus::CanFrame reply{0x1220ABCD, true, false, 6, {2,3,4,5,6,7}};
  bus.receive(reply);
  bus.receive(reply);
  hub.loop();
  assert(a.sent.size() == 4 && a.sent.back() == REPLY && b.sent.size() == 1);
  bus.receive({0x1220ABCD, true, false, 6, {2,3,4,5,6,8}});
  hub.loop();
  assert(!hub.route_available(32));
  bus.receive({0x1A0D0000, true, false, 8, {1,1,0,1}});
  hub.loop();
  assert(!hub.route_available(13));
#endif
  std::puts("PASS: LightHub PI simulation");
}
