#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

#include "esphome/components/canbus/canbus.h"
#include "esphome/core/component.h"
#include "esphome/core/hal.h"

#include "lighthub_protocol.h"

namespace esphome::light {
class LightState;
}

namespace esphome::lighthub {

using namespace ::lighthub_protocol;

inline constexpr const char *const LH_TAG = "lighthub";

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

// Configured at code generation time. Observing traffic never allocates a new device.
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

enum class DeviceEvent : uint8_t { ONLINE, OFFLINE, RESTART, MODE_CHANGE, CONFLICT };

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
  };

  void set_canbus(canbus::Canbus *canbus) { this->canbus_ = canbus; }
  void set_controller_id(uint8_t controller_id) { this->controller_id_ = controller_id; }
  void set_status_timeout_ms(uint32_t timeout_ms) { this->status_timeout_ms_ = timeout_ms; }
  void set_heartbeat_interval_ms(uint32_t interval_ms) { this->heartbeat_interval_ms_ = interval_ms; }
  void add_listener(LighthubListener *listener) { this->listeners_.push_back(listener); }
  void monitor_device(uint8_t device, uint64_t mac, uint32_t timeout_ms) {
    this->devices_.push_back({device, mac, timeout_ms});
  }
  /// Register a local root RGB item owned by this controller_id.
  void register_local_rgb(uint16_t item_id, light::LightState *light) {
    this->local_rgb_items_.push_back({item_id, light});
  }
  /// Publish only filtered samples, never a cached or fabricated reading.
  template<typename Sensor> void register_local_sensor(uint16_t item_id, Sensor *source, bool celsius) {
    source->add_on_state_callback([this, item_id, celsius](float value) {
      this->report_local_sensor_(item_id, value, celsius);
    });
  }
  const DeviceInfo *get_device(uint32_t device) const;
  bool bus_off() const { return this->bus_off_; }
  bool transport_available() const {
    return this->canbus_ != nullptr && !this->bus_off_ && !this->canbus_->get_status().bus_off;
  }
  bool route_available(uint32_t device) const;
  bool device_online(uint32_t device) const;
  bool device_in_app(uint32_t device) const;
  bool has_capability(uint32_t device, uint32_t mask) const;
  void add_device_callback(std::function<void(DeviceEvent, uint8_t)> cb) { this->device_callbacks_.push_back(cb); }
  void add_status_callback(std::function<void(StatusEvent)> cb) { this->status_callbacks_.push_back(cb); }
  void add_command_failed_callback(std::function<void(uint32_t, uint32_t)> cb) {
    this->command_failed_callbacks_.push_back(cb);
  }
  void command_failed(uint32_t target, uint32_t item);

  uint32_t get_status_timeout_ms() const { return this->status_timeout_ms_; }
  const Counters &get_counters() const { return this->counters_; }

  void setup() override;
  void loop() override;
  void dump_config() override;

  /// Queue one legacy itemCommand frame. Returns true only when the CAN driver accepted it for TX.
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
  struct RxFrame {
    CanIdentifier id{};
    uint32_t received_ms{0};
    std::array<uint8_t, 8> data{};
    uint8_t dlc{0};
  };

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
  struct LocalRgbItem {
    uint16_t item_id;
    light::LightState *light;
    bool reported_valid{false};
    bool reported_on{false};
    uint32_t reported_hsv{0};
  };
  void poll_local_rgb_statuses_();
  LocalRgbItem *find_local_rgb_(uint16_t item_id);
  const LocalRgbItem *find_local_rgb_(uint16_t item_id) const;
  bool is_local_command_target_(const CanIdentifier &id) const;
  void handle_local_command_(LocalRgbItem &item, const ItemCommandPayload &payload);
  void report_local_sensor_(uint16_t item_id, float value, bool celsius);
  bool send_local_status_(uint16_t item_id, const ItemCommandPayload &status);
  DeviceInfo *find_device_(uint8_t device);
  bool blocked_(uint8_t device) const;
  void invalidate_(uint8_t device);
  void observe_lookup_(const RxFrame &frame);
  void observe_activity_(DeviceInfo &device, uint32_t received_ms);
  void on_can_frame_(const canbus::CanFrame &frame);
  bool enqueue_rx_(const RxFrame &frame);
  void process_frame_(const RxFrame &frame);
  bool send_frame_(uint32_t id, const uint8_t *data, uint8_t dlc);
  bool send_capabilities_response_();
  bool send_heartbeat_(uint32_t now);
  void remember_capabilities_(uint8_t device, const Capabilities &caps, uint32_t now);

  canbus::Canbus *canbus_{nullptr};
  uint8_t controller_id_{0};
  uint32_t status_timeout_ms_{120000};
  uint32_t heartbeat_interval_ms_{30000};
  uint32_t last_poll_ms_{0};
  uint32_t last_heartbeat_ms_{0};
  std::vector<LighthubListener *> listeners_;
  std::vector<DeviceInfo> devices_;
  std::vector<LocalRgbItem> local_rgb_items_;
  std::vector<std::function<void(DeviceEvent, uint8_t)>> device_callbacks_;
  std::vector<std::function<void(StatusEvent)>> status_callbacks_;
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
