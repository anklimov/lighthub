#include <cassert>
#include <cstdio>
#include "lighthub_entity.h"
#ifdef USE_LIGHT
#include "esphome/components/light/light_state.h"
#endif

using namespace esphome;
using namespace esphome::lighthub;

struct Relay : LighthubItemListener {
  using LighthubItemListener::can_write_;
  bool state{false};
  int updates{0};
  bool handle_status(const StatusEvent &event) override {
    if (!command_to_bool(event.command, state))
      return false;
    ++updates;
    return true;
  }
};

static constexpr canbus::CanFrame STATUS{0x1115007F, true, false, 8, {COMMAND_OFF}};
static constexpr canbus::CanFrame CAPS{0x1A150000, true, false, 8, {1, 1, CAP_ITEM_QUERY}};
static constexpr canbus::CanFrame APP{0x02000000, true, false, 8, {2, 3, 4, 5, 6, 7, 42, 0x14}};
static constexpr canbus::CanFrame ASSIGN{0x1215ABCD, true, false, 6, {2, 3, 4, 5, 6, 7}};

struct Bench {
  canbus::Canbus bus;
  LighthubComponent hub;
  Relay relay;
  int stale{0}, rejected{0}, reports{0};
  std::vector<DeviceEvent> events;

  explicit Bench(uint64_t mac = 0) {
    now_ms = 100;
    hub.set_canbus(&bus);
    hub.monitor_device(21, mac, 3000);
    hub.monitor_device(22, 0, 3000);
    hub.set_status_timeout_ms(1000);
    hub.setup();
    relay.set_parent(&hub);
    relay.set_controller_id(21);
    relay.set_item_id(1);
    relay.set_require_fresh_status(true);
    relay.setup_binding();
    relay.add_stale_callback([this]() { ++stale; });
    hub.add_command_failed_callback([this](uint32_t dev, uint32_t item) {
      assert(dev == 21 && item == 1);
      ++rejected;
    });
    hub.add_device_callback([this](DeviceEvent event, uint8_t dev) {
      if (dev == 21)
        events.push_back(event);
    });
    hub.add_status_callback([this](StatusEvent event) {
      assert(event.source_device == 21 && event.item == 1);
      ++reports;
    });
  }
  void receive(const canbus::CanFrame &frame) {
    bus.receive(frame);
    hub.loop();
  }
};

static void test_discovery() {
  Bench b(0x020304050607ULL);
  const auto *node = b.hub.get_device(21);
  b.receive(STATUS);
  assert(!b.relay.can_write_() && b.rejected == 1 && b.reports == 0);
  assert(!b.hub.request_capabilities(21) && !b.hub.route_available(21));
  auto legacy = APP;
  legacy.can_data_length_code = 6;
  b.receive(legacy);
  b.receive(ASSIGN);
  assert(node->identified && node->config_crc == 0xABCD && !node->mode_known);
  assert(b.hub.device_online(21) && !b.hub.device_in_app(21) && b.bus.sent.empty());
  b.receive(STATUS);
  b.receive(CAPS);
  assert(b.relay.can_write_() && b.hub.has_capability(21, CAP_ITEM_QUERY));
  auto boot = APP;
  boot.data[7] = 0x15;
  b.receive(boot);
  assert(node->maintenance() && !b.relay.can_write_() && b.stale == 1);
  assert(!b.hub.has_capability(21, CAP_ITEM_QUERY));
  assert(!b.hub.send_command(21, 1, 63, 1, COMMAND_ON, 0, 0));
  b.receive(ASSIGN);
  b.receive(STATUS);
  b.receive(CAPS);
  assert(!b.relay.has_fresh_status() && !b.hub.refresh(21, 1, 0));
  boot.data[7] = 0x16;
  b.receive(boot);
  b.receive(ASSIGN);
  assert(node->lookup.mode == LookupMode::Recovery);
  b.receive(legacy);
  b.receive(ASSIGN);
  assert(node->maintenance());  // no downgrade to app by a legacy request
  b.receive(APP);
  now_ms += 5001;
  b.receive(ASSIGN);
  assert(node->maintenance());  // expired correlation
  b.receive(APP);
  b.receive(ASSIGN);
  assert(b.hub.device_in_app(21) && node->lookup.target == 42 && node->lookup.otaCapable);
  assert(!b.relay.has_fresh_status() && !b.hub.has_capability(21, CAP_ITEM_QUERY));
  b.receive(STATUS);
  assert(b.relay.can_write_());
  b.receive({0x1A150000, true, false, 8, {1, 1, 4, 1}});
  assert(node->maintenance() && !b.relay.has_fresh_status());
  b.receive({0x1215ABCD, true, false, 6, {2, 3, 4, 5, 6, 8}});
  b.receive(ASSIGN);
  assert(node->conflict && b.hub.get_counters().conflicts == 1);
  assert(!b.hub.route_available(21) && b.hub.route_available(22));
  assert(b.bus.sent.empty());

  Bench unpinned;
  unpinned.receive(ASSIGN);
  assert(!unpinned.hub.device_online(21));  // a reply alone came from the master
  unpinned.receive({0x1216FFFF, true, false, 6, {2, 3, 4, 5, 6, 7}});
  assert(unpinned.hub.get_device(21)->conflict && unpinned.hub.get_device(22)->conflict);
}

static void test_liveness() {
  Bench b;
  const auto *node = b.hub.get_device(21);
  b.receive(STATUS);
  b.receive(STATUS);
  assert(b.events.size() == 1 && b.events.back() == DeviceEvent::ONLINE && b.reports == 2);
  now_ms += 1001;
  b.receive({0x16150006, true, false, 4, {20}});
  b.receive({0x16150008, true, false, 4, {0, 0, 1, 0}});
  assert(b.stale == 1 && !b.relay.can_write_() && b.hub.device_online(21));
  assert(node->has_heap && node->free_heap == 65536 && node->has_uptime && node->uptime == 20);
  b.receive(STATUS);
  b.receive(CAPS);
  b.receive({0x16150006, true, false, 4, {1}});
  assert(b.events.back() == DeviceEvent::RESTART && b.stale == 2 && !node->has_heap);
  assert(!b.hub.has_capability(21, CAP_ITEM_QUERY) && !b.relay.has_fresh_status());
  b.hub.set_status_timeout_ms(60000);
  b.receive(STATUS);
  now_ms += 3000;
  b.hub.loop();
  assert(b.events.back() == DeviceEvent::OFFLINE && b.stale == 3 && !b.relay.can_write_());
  b.receive(STATUS);
  b.receive(CAPS);
  assert(b.hub.refresh(21, 1, 0));
  b.bus.status.bus_off = true;
  assert(!b.hub.route_available(21));
  b.hub.loop();
  assert(!b.hub.has_capability(21, 1) && b.stale == 4 && !b.hub.device_online(21));
  b.bus.receive(STATUS);
  b.bus.status.bus_off = false;
  b.hub.loop();
  assert(!b.relay.can_write_() && b.bus.sent.empty());
  b.receive(STATUS);
  assert(b.relay.can_write_() && b.hub.get_counters().bus_off == 1);
}

static void test_traffic() {
  Bench b;
  for (int i = 0; i < 100; ++i) {
    b.bus.receive({0x03150001, true, false, 8, {}});
    b.bus.receive({0x04150001, true, false, 8, {}});
  }
  b.receive(STATUS);
  assert(b.relay.can_write_() && b.hub.get_counters().filtered == 200);
  for (size_t i = 0; i <= LighthubComponent::RX_QUEUE_SIZE; ++i)
    b.bus.receive(STATUS);
  assert(b.hub.get_counters().rx_queue_dropped == 1 && b.reports == 1);
  b.hub.loop();
  assert(b.reports == 9);
  b.hub.loop();
  assert(b.reports == 17);
  b.receive(CAPS);
  assert(!b.hub.refresh(21, 1, SUFFIX_VAL));
  assert(b.hub.refresh(21, 1, 0) && b.hub.refresh(21, 1, 0) && b.hub.refresh(21, 2, 2));
  b.hub.loop();
  assert(b.bus.sent.size() == 1 && b.bus.sent.back().can_id == 0x0A150000);
  now_ms += 100;
  b.hub.loop();
  assert(b.bus.sent.size() == 1);  // pre-probe cache is insufficient, even in the same ms
  b.receive(CAPS);
  assert(b.bus.sent.size() == 2 && b.bus.sent.back().can_id == 0x0915007F);
  now_ms += 100;
  b.hub.loop();
  assert(b.bus.sent.size() == 3 && b.bus.sent.back().can_id == 0x091500BF && b.bus.sent.back().data[0] == 2);
  now_ms += 100;
  assert(b.hub.refresh(22, 1, 0));
  b.hub.loop();
  now_ms += 1500;
  b.hub.loop();
  assert(b.bus.sent.size() == 4 && b.bus.sent.back().can_id == 0x0A160000);
  now_ms = UINT32_MAX - 100;
  b.receive({0x1A170000, true, false, 8, {1, 1, 1}});
  now_ms += 101;
  assert(b.hub.has_capability(23, 1));
  now_ms += LighthubComponent::CAPABILITIES_TTL_MS;
  assert(!b.hub.has_capability(23, 1));
}

static void test_sensor_and_toggle() {
  struct Source {
    std::function<void(float)> publish;
    void add_on_state_callback(std::function<void(float)> cb) { publish = cb; }
  } temp, other;
  canbus::Canbus bus;
  LighthubComponent hub;
  hub.set_controller_id(30);
  hub.set_canbus(&bus);
  hub.monitor_device(13, 0, 90000);
  hub.register_local_sensor(2, &temp, true);
  hub.register_local_sensor(3, &other, false);
  hub.setup();
  temp.publish(NAN);
  temp.publish(INFINITY);
  bus.receive({0x011E00BF, true, false, 8, {COMMAND_ON, 0, 1}});
  hub.loop();
  assert(bus.sent.empty());  // The sensor is never a command destination.
  temp.publish(42.5f);
  temp.publish(42.5f);
  assert(bus.sent.size() == 2);
  const uint8_t expected[] = {0, 8, 3, 0, 0, 0, 0x2A, 0x42};
  for (const auto &frame : bus.sent) {
    assert(frame.can_id == 0x111E00BF && frame.use_extended_id && !frame.remote_transmission_request);
    assert(frame.can_data_length_code == 8 && memcmp(frame.data, expected, 8) == 0);
  }
  other.publish(-12.0f);
  assert(bus.sent.back().can_id == 0x111E00FF && bus.sent.back().data[1] == STORAGE_FLOAT);
  assert(bitsToFloat(readLe32(bus.sent.back().data + 4)) == -12.0f);
  bus.status.bus_off = true;
  hub.loop();
  temp.publish(43.0f);
  bus.status.bus_off = false;
  hub.loop();
  assert(bus.sent.size() == 3);  // No replay of a measurement after recovery.
  assert(!hub.device_online(13));
  bus.receive({0x110D1C3F, true, false, 8, {COMMAND_DISABLE, STORAGE_INT32}});
  hub.loop();
  assert(hub.device_online(13) && hub.route_available(13));
  assert(hub.send_command(13, 112, 63, SUFFIX_CMD, COMMAND_TOGGLE, STORAGE_VOID, 0));
  hub.loop();
  assert(bus.sent.size() == 4 && bus.sent.back().can_id == 0x010D1C3F);
  const uint8_t toggle[] = {4, 0, 1, 0, 0, 0, 0, 0};
  assert(memcmp(bus.sent.back().data, toggle, 8) == 0);
}

static void test_rgb_codec() {
  uint8_t r = 0, g = 0, b = 0;
  assert(encode_rgb_value(0x12, 0x34, 0x56) == 0x123456U);
  assert(decode_rgb_value(STORAGE_RGB, 0x123456U, r, g, b));
  assert(r == 0x12 && g == 0x34 && b == 0x56);
  assert(decode_rgb_value(STORAGE_RGBW, 0xAA123456U, r, g, b));
  assert(r == 0x12 && g == 0x34 && b == 0x56);
  assert(!decode_rgb_value(STORAGE_HSV255, 0x123456U, r, g, b));
  assert(decode_hsv255_value(STORAGE_HSV255, (0U << 16) | (100U << 8) | 255U, r, g, b));
  assert(r == 255 && g == 0 && b == 0);
  assert(decode_hsv255_value(STORAGE_HSV255, (120U << 16) | (100U << 8) | 255U, r, g, b));
  assert(r == 0 && g == 255 && b == 0);
  assert(decode_hsv255_value(STORAGE_HSV255, (240U << 16) | (100U << 8) | 255U, r, g, b));
  assert(r == 0 && g == 0 && b == 255);
  assert(decode_hsv255_value(STORAGE_HSV255, 0, r, g, b));
  assert(r == 0 && g == 0 && b == 0);
  assert(!decode_hsv255_value(STORAGE_HSV255, (0U << 16) | (101U << 8) | 255U, r, g, b));
}

#ifdef USE_LIGHT
static void test_master_rgb() {
  Bench b;
  light::LightState led;
  b.hub.set_controller_id(30);
  b.hub.register_local_rgb(1, &led);
  auto check = [&](bool on, unsigned h, unsigned s, unsigned v) {
    assert(led.remote_values.is_on() == on);
    assert(b.bus.sent.size() == 1);
    const auto &frame = b.bus.sent.back();
    assert(frame.can_id == 0x111E007F && frame.use_extended_id && frame.can_data_length_code == 8);
    assert(frame.data[0] == (on ? COMMAND_ON : COMMAND_OFF) && frame.data[1] == STORAGE_HSV255);
    assert(frame.data[2] == SUFFIX_NONE && frame.data[3] == 0);
    assert(readLe32(frame.data + 4) == ((h << 16) | (s << 8) | v));
    b.bus.sent.clear();
  };
  b.hub.loop();
  check(false, 0, 0, 255);
  // Wire bytes produced by Item::remoteCtrl for /cmd ON, /set 120,100 and /set 64.
  constexpr canbus::CanFrame on{0x011E007F, true, false, 8, {1, 0, 1}};
  constexpr canbus::CanFrame off{0x011E007F, true, false, 8, {2, 0, 1}};
  b.receive(on);
  check(true, 0, 0, 255);
  b.receive({0x011E007F, true, false, 8, {0, 3, 2, 0, 0, 100, 120, 0}});
  check(true, 120, 100, 255);
  assert(led.remote_values.green == 1 && led.remote_values.red == 0 && led.remote_values.blue == 0);
  b.receive({0x011E007F, true, false, 8, {0, 10, 2, 0, 64}});
  check(true, 120, 100, 64);
  assert(std::lround(led.remote_values.brightness * 255) == 64);
  b.receive(off);
  check(false, 120, 100, 64);
  b.receive(on);
  check(true, 120, 100, 64);
  // A single HA change may queue HS, brightness and ON before the next loop.
  b.bus.receive({0x011E007F, true, false, 8, {0, 3, 2, 0, 0, 75, 44, 1}});
  b.bus.receive({0x011E007F, true, false, 8, {0, 10, 2, 0, 1}});
  b.receive(on);
  check(true, 300, 75, 1);
  b.receive({0x011E007F, true, false, 8, {0, 10, 2, 0, 0}});
  check(false, 300, 75, 1);
  b.receive({0x011E007F, true, false, 8, {0, 4, 6, 0, 0, 0, 32}});
  check(true, 0, 100, 32);
  b.receive({0x011E007F, true, false, 8, {0, 2, 2, 0, 97, 100, 240}});
  check(true, 240, 100, 97);
  b.receive({0x011E007F, true, false, 8, {0, 10, 2, 0, 0, 1}});
  b.receive({0x011E007F, true, false, 8, {0, 3, 2, 0, 0, 101, 57}});
  b.receive({0x0100007F, true, false, 8, {2, 0, 1}});
  b.receive({0x011E0041, true, false, 8, {2, 0, 1}});
  assert(b.bus.sent.empty() && led.remote_values.on);
  led.remote_values.brightness = 0.5f;
  b.hub.loop();
  check(true, 240, 100, 128);
  b.bus.result = canbus::ERROR_FAIL;
  b.receive(off);
  assert(!led.remote_values.on && b.hub.get_counters().tx_errors == 1);
  b.bus.result = canbus::ERROR_OK;
  b.hub.loop();
  assert(b.bus.sent.empty());  // No automatic retry.
  b.receive(off);
  check(false, 240, 100, 128);  // Explicit repeat resynchronizes the master.
}
#endif

int main() {
  test_rgb_codec();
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
  test_discovery();
  test_liveness();
  test_traffic();
  test_sensor_and_toggle();
#ifdef USE_LIGHT
  test_master_rgb();
#endif
  std::puts("PASS: LightHub gateway with simulated CAN and clock");
}
