#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#ifndef LIGHTHUB_RADIO_ONLY
#include "esphome/components/canbus/canbus.h"
#endif
#ifdef USE_LIGHTHUB_RADIO
#include "esphome/components/packet_interface/packet_interface.h"
#endif
#include "lighthub_frame.h"

namespace esphome::light {
class LightState;
}

namespace esphome::lighthub {

using namespace ::lighthub_protocol;

inline constexpr const char *const LH_TAG = "lighthub";

enum NumericType : uint8_t {
  VALUE_AUTO, VALUE_TENS, VALUE_FLOAT, VALUE_INT32, VALUE_UINT32, VALUE_PERCENTS255, VALUE_CELSIUS, VALUE_FAHRENHEIT
};

/// Decoded item report. The source is the owner of the reported channel.
struct StatusEvent {
  uint32_t received_ms{0};
  uint8_t source_device{0};
  uint16_t item{0};
  uint8_t subitem{0};
  uint8_t suffix{0};
  uint8_t command{0};
  uint8_t arg_type{0};
  uint8_t cmd_effect{0};
  uint8_t cmd_param{0};
  uint32_t parameter{0};
};

/// MAC lookup request or assignment. Only extended requests carry a profile.
struct DiscoveryEvent {
  uint64_t mac;
  uint8_t controller_id;  // 0 on request
  uint16_t config_crc;    // reply only
  bool extended;
  LookupInfo profile;     // valid only when extended
};

struct MetricEvent {
  uint8_t controller_id;
  uint16_t metric_id;
  uint32_t value;
};

/// One configured peer. Observing traffic never allocates a new device.
struct DeviceInfo {
  uint8_t id;
  uint64_t mac;
  uint32_t timeout_ms;
  bool identified{false};
  uint16_t config_crc{0};
  bool conflict{false};
  bool mode_known{false};
  LookupInfo lookup{};
  bool seen{false};
  uint32_t last_seen_ms{0};
  bool has_uptime{false};
  uint32_t uptime{0};
  bool has_heap{false};
  uint32_t free_heap{0};
  bool reported_online{false};
  int reported_mode{-1};

  bool maintenance() const { return mode_known && lookup.mode != LookupMode::App; }
  bool blocked() const { return conflict || maintenance() || (mac != 0 && !identified); }
  bool online(uint32_t now) const { return seen && !conflict && now - last_seen_ms < timeout_ms; }
};

enum class DeviceEvent : uint8_t { ONLINE, OFFLINE, RESTART, MODE_CHANGE, CONFLICT, SESSION_UP, SESSION_DOWN };

struct CapabilitiesInfo {
  uint8_t device_id{0};
  uint8_t major{0};
  uint8_t minor{0};
  uint32_t flags{0};
  uint32_t received_ms{0};
  bool valid{false};
};

class LighthubListener {
 public:
  virtual ~LighthubListener() = default;
  virtual void on_lighthub_status(const StatusEvent &event) = 0;
  // Zero invalidates all devices on this bus.
  virtual void on_lighthub_reset(uint8_t device) { (void) device; }
  virtual void on_lighthub_poll(uint32_t now) { (void) now; }
};

/**
 * @brief Bind local ESPHome entities and remote items to the LightHub protocol.
 *
 * A nonzero controller ID identifies the owner of local items. A panel
 * with ID zero can still read and control other nodes. Status listeners
 * update their own freshness timers independently of device heartbeats.
 * The optional ESP-NOW transport is experimental.
 */
class LighthubComponent : public Component {
 public:
  static constexpr size_t RX_QUEUE_SIZE = 16;
  static constexpr size_t CAPABILITIES_CACHE_SIZE = 8;
  static constexpr uint32_t CAPABILITIES_TTL_MS = 120000;

  struct Counters {
    uint32_t frames_rx{0};
    uint32_t frames_tx{0};
    uint32_t tx_errors{0};
    uint32_t status_events{0};
    uint32_t capability_requests{0};
    uint32_t capability_responses{0};
    uint32_t heartbeats{0};
    uint32_t rx_queue_dropped{0};
    uint32_t rtr_dropped{0};
    uint32_t malformed{0};
    uint32_t unsupported{0};
    uint32_t wrong_target{0};
    uint32_t filtered{0};
    uint32_t bus_off{0};
    uint32_t conflicts{0};
    uint32_t refresh_dropped{0};
    uint32_t announcements{0};
    uint32_t query_answers{0};
    uint32_t radio_rx{0}, radio_tx{0}, policy_dropped{0}, expired{0}, forwarded{0}, session_resets{0};
  };

#ifndef LIGHTHUB_RADIO_ONLY
  void set_canbus(canbus::Canbus *canbus) { this->canbus_ = canbus; }
#endif
#ifdef USE_LIGHTHUB_RADIO
  void add_radio_peer(packet_interface::PacketInterface *link, uint8_t id, uint64_t mac,
                      std::vector<uint8_t> targets, std::vector<uint8_t> subscriptions,
                      bool downlink, bool publish);
  bool session_connected(uint8_t peer) const;
#endif
  void set_controller_id(uint8_t controller_id) { this->controller_id_ = controller_id; }
  void set_discovery_mac(uint64_t mac) { this->local_mac_ = mac; }
  bool local_conflict() const { return this->local_conflict_; }
  bool assignment_confirmed() const { return this->confirmed_ && !this->local_conflict_; }
  uint16_t config_crc() const { return this->config_crc_; }
  void set_status_timeout_ms(uint32_t timeout_ms) { this->status_timeout_ms_ = timeout_ms; }
  void set_heartbeat_interval_ms(uint32_t interval_ms) { this->heartbeat_interval_ms_ = interval_ms; }
  void add_listener(LighthubListener *listener) { this->listeners_.push_back(listener); }
  void monitor_device(uint8_t device, uint64_t mac, uint32_t timeout_ms) {
    this->devices_.push_back({device, mac, timeout_ms});
  }
  /// Register a local root RGB item owned by this controller_id.
  void register_local_rgb(uint16_t item_id, light::LightState *light, bool rgbw = false);
  template<typename Source> void register_local_binary(uint16_t id, Source *source) {
    this->locals_.push_back({id, [source](ItemCommandPayload &out) {
      if (!source->has_state())
        return false;
      out.cmdCode = source->state ? COMMAND_ON : COMMAND_OFF;
      return true;
    }});
  }
  template<typename Switch> void register_local_switch(uint16_t id, Switch *source) {
    this->register_local_binary(id, source);
    this->locals_.back().write = [source](const ItemCommandPayload &in) {
      if (in.argType != STORAGE_VOID || in.suffixCode > SUFFIX_CMD)
        return false;
      if (in.cmdCode == COMMAND_TOGGLE && source->has_state())
        source->toggle();
      else if (in.cmdCode == COMMAND_ON || in.cmdCode == COMMAND_OFF)
        source->control(in.cmdCode == COMMAND_ON);
      else
        return false;
      return true;
    };
  }
  template<typename Number> void register_local_number(uint16_t id, Number *source, NumericType type) {
    this->locals_.push_back({id, [source, type](ItemCommandPayload &out) {
      return source->has_state() && encode_number_(type, source->state, out);
    }, [source, type](const ItemCommandPayload &in) {
      float value;
      if (!decode_number_(type, in, value) || value < source->traits.get_min_value() ||
          value > source->traits.get_max_value())
        return false;
      auto call = source->make_call();
      call.set_value(value);
      call.perform();
      return true;
    }});
  }
  /// Publish only filtered samples, never a cached or fabricated reading.
  template<typename Sensor> void register_local_sensor(uint16_t item_id, Sensor *source, NumericType type) {
    source->add_on_state_callback([this, item_id, type](float value) {
      this->report_local_sensor_(item_id, value, type);
    });
  }
  /// Return the configured peer, or nullptr if it is not monitored.
  const DeviceInfo *get_device(uint32_t device) const;
  bool bus_off() const { return this->bus_off_; }
  bool transport_available() const;
  /// Check transport and addressing, not item freshness or execution.
  bool route_available(uint32_t device) const;
  /// Check recent activity, which may include traffic from a bootloader.
  bool device_online(uint32_t device) const;
  bool device_in_app(uint32_t device) const;
  bool has_capability(uint32_t device, uint32_t mask) const;
  void add_device_callback(std::function<void(DeviceEvent, uint8_t)> cb) { this->device_callbacks_.push_back(cb); }
  void add_status_callback(std::function<void(StatusEvent)> cb) { this->status_callbacks_.push_back(cb); }
  void add_discovery_callback(std::function<void(DiscoveryEvent)> cb) { this->discovery_callbacks_.push_back(cb); }
  void add_metric_callback(std::function<void(MetricEvent)> cb) { this->metric_callbacks_.push_back(cb); }
  void add_capabilities_callback(std::function<void(CapabilitiesInfo)> cb) {
    this->capabilities_callbacks_.push_back(cb);
  }
  void add_local_command_callback(std::function<void(uint16_t, ItemCommandPayload)> cb) {
    this->local_command_callbacks_.push_back(cb);
  }
  void register_command_item(uint16_t item) { this->command_items_.push_back(item); }
  bool report_status(uint32_t item, uint32_t suffix, uint32_t command, uint32_t type, uint32_t parameter,
                     uint8_t effect, uint8_t param);
  void add_command_failed_callback(std::function<void(uint32_t, uint32_t)> cb) {
    this->command_failed_callbacks_.push_back(cb);
  }
  void command_failed(uint32_t target, uint32_t item);

  uint32_t get_status_timeout_ms() const { return this->status_timeout_ms_; }
  const Counters &get_counters() const { return this->counters_; }

  void setup() override;
  void loop() override;
  void dump_config() override;

  /// Acceptance by the selected transport is not execution by the remote device.
  bool send_command(uint32_t target, uint32_t item, uint32_t subitem, uint32_t suffix, uint32_t command,
                    uint32_t arg_type, uint32_t parameter, uint8_t cmd_effect = 0, uint8_t cmd_param = 0);

  /// Send a capability-gated itemQuery. Unknown capabilities and unsupported peers refuse to send.
  bool send_item_query(uint32_t target, uint32_t item, uint32_t subitem, uint32_t suffix);

  /// Request protocol capabilities from a remote controller.
  bool request_capabilities(uint32_t target);
  /// Schedule one read, coalescing requests for the same root item. No command retries.
  bool refresh(uint32_t target, uint32_t item, uint32_t suffix);

  bool get_capabilities(uint8_t target, CapabilitiesInfo &out) const;

 protected:
  using RxFrame = Frame;
#ifdef USE_LIGHTHUB_RADIO
  struct Peer {
    packet_interface::PacketInterface *link;
    uint8_t id;
    uint64_t mac;
    std::vector<uint8_t> targets, subscriptions;
    bool downlink, publish;
    bool connected{false}, reset{false}, pending{false}, conflict{false};
    uint32_t lookup_ms{0};
    std::array<Frame, 4> queue{};
    size_t head{0}, count{0};
  };
  std::vector<Peer> peers_;
  void setup_radio_();
  void poll_radio_();
  bool available_radio_(uint8_t device) const;
  bool send_radio_(Peer &peer, const Frame &frame);
  bool originate_(const Frame &frame);
  void process_radio_(Peer &peer, const Frame &frame);
  bool forward_can_(Frame &frame);
  Peer *radio_peer_(uint8_t id);
#endif

  struct PendingLookup {
    uint64_t mac{0};
    uint32_t received_ms{0};
    LookupInfo info{};
    bool extended{false};
  };
  struct Refresh {
    uint8_t device{0};
    uint16_t item{0};
    uint8_t suffix{0};
    uint32_t started_ms{0};
    bool waiting{false};
    bool answered{false};
  };
  void poll_refresh_(uint32_t now);
  void notify_device_(DeviceEvent event, uint8_t device);
  void publish_device_changes_(uint32_t now);
  bool try_command_(uint32_t target, uint32_t item, uint32_t subitem, uint32_t suffix,
                    uint32_t command, uint32_t arg_type, uint32_t parameter, uint8_t cmd_effect, uint8_t cmd_param);
  struct LocalItem {
    uint16_t item_id;
    std::function<bool(ItemCommandPayload &)> read;
    std::function<bool(const ItemCommandPayload &)> write{};
    bool reported_valid{false};
    ItemCommandPayload last{};
  };
  void poll_local_statuses_();
  LocalItem *find_local_(const CanIdentifier &id);
  static bool handle_rgb_(light::LightState *state, const ItemCommandPayload &payload, bool rgbw);
  static bool encode_number_(NumericType type, float value, ItemCommandPayload &out);
  static bool decode_number_(NumericType type, const ItemCommandPayload &in, float &value);
  void report_local_sensor_(uint16_t item_id, float value, NumericType type);
  void announce_();
  bool send_local_status_(uint16_t item_id, const ItemCommandPayload &status);
  DeviceInfo *find_device_(uint8_t device);
  bool blocked_(uint8_t device) const;
  void invalidate_(uint8_t device);
  void observe_lookup_(const RxFrame &frame);
  void observe_activity_(DeviceInfo &device, uint32_t received_ms);
#ifndef LIGHTHUB_RADIO_ONLY
  void on_can_frame_(const canbus::CanFrame &frame);
  canbus::Canbus *canbus_{nullptr};
#endif
  bool can_available_() const;
  bool send_can_(const Frame &frame);
  bool enqueue_rx_(const RxFrame &frame);
  void process_frame_(const RxFrame &frame);
  bool send_frame_(uint32_t id, const uint8_t *data, uint8_t dlc);
  bool send_capabilities_response_();
  bool send_heartbeat_(uint32_t now);
  void remember_capabilities_(uint8_t device, const Capabilities &caps, uint32_t now);

  uint8_t controller_id_{0};
  uint32_t status_timeout_ms_{120000};
  uint32_t heartbeat_interval_ms_{30000};
  uint32_t last_poll_ms_{0};
  uint32_t last_heartbeat_ms_{0};
  std::vector<LighthubListener *> listeners_;
  std::vector<DeviceInfo> devices_;
  std::vector<LocalItem> locals_;
  uint64_t local_mac_{0};
  uint16_t config_crc_{0};
  bool local_conflict_{false};
  bool confirmed_{false};
  bool announcing_{false};
  bool assignment_pending_{false};
  uint32_t last_announcement_ms_{0};
  std::vector<std::function<void(DeviceEvent, uint8_t)>> device_callbacks_;
  std::vector<std::function<void(StatusEvent)>> status_callbacks_;
  std::vector<std::function<void(DiscoveryEvent)>> discovery_callbacks_;
  std::vector<std::function<void(MetricEvent)>> metric_callbacks_;
  std::vector<std::function<void(CapabilitiesInfo)>> capabilities_callbacks_;
  std::vector<std::function<void(uint16_t, ItemCommandPayload)>> local_command_callbacks_;
  std::vector<uint16_t> command_items_;
  std::vector<std::function<void(uint32_t, uint32_t)>> command_failed_callbacks_;
  bool reporting_failure_{false};
  std::array<PendingLookup, 8> lookups_{};
  std::array<Refresh, 8> refreshes_{};
  uint32_t last_read_ms_{0};
  bool bus_off_{false};

  std::array<RxFrame, RX_QUEUE_SIZE> rx_queue_{};
  size_t rx_head_{0};
  size_t rx_tail_{0};
  size_t rx_count_{0};

  std::array<CapabilitiesInfo, CAPABILITIES_CACHE_SIZE> capabilities_cache_{};
  Counters counters_{};
};

}  // namespace esphome::lighthub
