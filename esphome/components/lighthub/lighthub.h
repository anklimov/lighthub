#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "esphome/components/canbus/canbus.h"
#include "esphome/core/component.h"
#include "esphome/core/hal.h"

#include "lighthub_protocol.h"

namespace esphome::lighthub {

using namespace ::lighthub_protocol;

inline constexpr const char *const LH_TAG = "lighthub";

struct StatusEvent {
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
  virtual void on_lighthub_poll(uint32_t now) { (void) now; }
};

class LighthubComponent : public Component {
 public:
  static constexpr size_t RX_QUEUE_SIZE = 16;
  static constexpr size_t CAPABILITIES_CACHE_SIZE = 8;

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
  };

  void set_canbus(canbus::Canbus *canbus) { this->canbus_ = canbus; }
  void set_controller_id(uint8_t controller_id) { this->controller_id_ = controller_id; }
  void set_status_timeout_ms(uint32_t timeout_ms) { this->status_timeout_ms_ = timeout_ms; }
  void set_heartbeat_interval_ms(uint32_t interval_ms) { this->heartbeat_interval_ms_ = interval_ms; }
  void add_listener(LighthubListener *listener) { this->listeners_.push_back(listener); }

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

  bool get_capabilities(uint8_t target, CapabilitiesInfo &out) const;

 protected:
  struct RxFrame {
    uint32_t id{0};
    std::array<uint8_t, 8> data{};
    uint8_t dlc{0};
    bool extended{false};
    bool rtr{false};
  };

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

  std::array<RxFrame, RX_QUEUE_SIZE> rx_queue_{};
  size_t rx_head_{0};
  size_t rx_tail_{0};
  size_t rx_count_{0};

  std::array<CapabilitiesInfo, CAPABILITIES_CACHE_SIZE> capabilities_cache_{};
  Counters counters_{};
};

}  // namespace esphome::lighthub
