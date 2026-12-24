#include "lighthub.h"

#include <cinttypes>
#include <cstring>

#include "esphome/core/log.h"

namespace esphome::lighthub {

static const char *const TAG = "lighthub";

// Keep templated action inputs wide until validated: e.g. 277 must not address controller 21.
static bool valid_target(uint32_t target) {
  if (target == 0 || target > UINT8_MAX) {
    ESP_LOGW(TAG, "Invalid controller ID: %" PRIu32, target);
    return false;
  }
  return true;
}

static bool valid_address(uint32_t item, uint32_t subitem, uint32_t suffix) {
  if (item == 0 || item > 1023 || subitem > 63 || suffix > UINT8_MAX) {
    ESP_LOGW(TAG, "Invalid item address or suffix");
    return false;
  }
  return true;
}

void LighthubComponent::setup() {
  if (this->canbus_ == nullptr) {
    ESP_LOGE(TAG, "No CAN bus configured");
    this->mark_failed();
    return;
  }
  this->canbus_->add_frame_callback([this](const canbus::CanFrame &frame) { this->on_can_frame_(frame); });
  const uint32_t now = millis();
  this->last_poll_ms_ = now;
  this->last_heartbeat_ms_ = now;
}

void LighthubComponent::dump_config() {
  ESP_LOGCONFIG(TAG,
                "LightHub protocol %u.%u:\n"
                "  Controller ID: %u\n"
                "  Status timeout: %" PRIu32 " ms\n"
                "  Heartbeat interval: %" PRIu32 " ms\n"
                "  RX queue: %u\n"
                "  Counters: rx=%" PRIu32 " tx=%" PRIu32 " tx_errors=%" PRIu32 " status=%" PRIu32
                " malformed=%" PRIu32 " rtr_dropped=%" PRIu32 " queue_dropped=%" PRIu32,
                static_cast<unsigned>(VERSION_MAJOR), static_cast<unsigned>(VERSION_MINOR),
                static_cast<unsigned>(this->controller_id_), this->status_timeout_ms_, this->heartbeat_interval_ms_,
                static_cast<unsigned>(this->rx_count_), this->counters_.frames_rx,
                this->counters_.frames_tx, this->counters_.tx_errors, this->counters_.status_events,
                this->counters_.malformed, this->counters_.rtr_dropped, this->counters_.rx_queue_dropped);
}

void LighthubComponent::loop() {
  // Bounded per-loop work keeps the component loop non-blocking.
  for (size_t i = 0; i < 8 && this->rx_count_ > 0; ++i) {
    const RxFrame frame = this->rx_queue_[this->rx_head_];
    this->rx_head_ = (this->rx_head_ + 1) % RX_QUEUE_SIZE;
    this->rx_count_--;
    this->process_frame_(frame);
  }

  const uint32_t now = millis();
  if (this->status_timeout_ms_ != 0 && now - this->last_poll_ms_ >= 1000) {
    this->last_poll_ms_ = now;
    for (auto *listener : this->listeners_) {
      if (listener != nullptr) {
        listener->on_lighthub_poll(now);
      }
    }
  }

  if (this->controller_id_ != 0 && this->heartbeat_interval_ms_ != 0 &&
      now - this->last_heartbeat_ms_ >= this->heartbeat_interval_ms_) {
    this->last_heartbeat_ms_ = now;
    this->send_heartbeat_(now);
  }
}

void LighthubComponent::on_can_frame_(const canbus::CanFrame &frame) {
#ifdef USE_CANBUS_FD
  if (frame.fd) {
    this->counters_.unsupported++;
    return;
  }
#endif
  RxFrame queued;
  queued.id = frame.can_id;
  queued.extended = frame.use_extended_id;
  queued.rtr = frame.remote_transmission_request;
  queued.dlc = frame.can_data_length_code;
  if (queued.dlc > canbus::CAN_MAX_DATA_LENGTH) {
    this->counters_.malformed++;
    return;
  }
  if (!queued.rtr && queued.dlc != 0) {
    std::memcpy(queued.data.data(), frame.data, queued.dlc);
  }
  if (!this->enqueue_rx_(queued)) {
    this->counters_.rx_queue_dropped++;
    ESP_LOGW(TAG, "RX queue full, dropping CAN frame");
  }
}

bool LighthubComponent::enqueue_rx_(const RxFrame &frame) {
  if (this->rx_count_ >= RX_QUEUE_SIZE) {
    return false;
  }
  this->rx_queue_[this->rx_tail_] = frame;
  this->rx_tail_ = (this->rx_tail_ + 1) % RX_QUEUE_SIZE;
  this->rx_count_++;
  return true;
}

bool LighthubComponent::send_frame_(uint32_t id, const uint8_t *data, uint8_t dlc) {
  if (this->canbus_ == nullptr || id > 0x1FFFFFFFUL || dlc > canbus::CAN_MAX_DATA_LENGTH) {
    this->counters_.tx_errors++;
    return false;
  }
  canbus::CanFrame frame{};
  frame.use_extended_id = true;
  frame.remote_transmission_request = false;
  frame.can_id = id;
  frame.can_data_length_code = dlc;
  if (data != nullptr && dlc != 0) {
    std::memcpy(frame.data, data, dlc);
  }
  const canbus::Error error = this->canbus_->send_data(frame);
  if (error != canbus::ERROR_OK) {
    this->counters_.tx_errors++;
    ESP_LOGW(TAG, "CAN TX rejected: error=%u", static_cast<unsigned>(error));
    return false;
  }
  this->counters_.frames_tx++;
  return true;
}

bool LighthubComponent::send_command(uint32_t target, uint32_t item, uint32_t subitem, uint32_t suffix,
                                     uint32_t command, uint32_t arg_type, uint32_t parameter, uint8_t cmd_effect,
                                     uint8_t cmd_param) {
  if (!valid_target(target) || !valid_address(item, subitem, suffix)) {
    return false;
  }
  if (command > UINT8_MAX || arg_type >= STORAGE_STRING) {
    ESP_LOGW(TAG, "Invalid command or unsupported storage type");
    return false;
  }
  uint16_t subj = 0;
  if (!encodeItemAddress(item, subitem, subj)) {
    return false;
  }
  ItemCommandPayload payload{};
  payload.cmdCode = command;
  payload.argType = arg_type;
  payload.cmdEffect = cmd_effect;
  payload.suffixCode = suffix;
  payload.cmdParam = cmd_param;
  payload.parameter = parameter;
  uint8_t data[8];
  if (!encodeItemCommand(payload, data)) {
    ESP_LOGW(TAG, "Invalid itemCommand payload");
    return false;
  }
  uint32_t id = 0;
  if (!encodeCanIdentifier(subj, target, itemCommand, false, id)) {
    return false;
  }
  return this->send_frame_(id, data, 8);
}

bool LighthubComponent::send_item_query(uint32_t target, uint32_t item, uint32_t subitem, uint32_t suffix) {
  if (!valid_target(target) || !valid_address(item, subitem, suffix)) {
    return false;
  }
  CapabilitiesInfo caps;
  if (!this->get_capabilities(target, caps)) {
    ESP_LOGW(TAG, "No verified capabilities for controller %" PRIu32 "; request capabilities first", target);
    return false;
  }
  if (caps.major != VERSION_MAJOR) {
    ESP_LOGW(TAG, "Controller %" PRIu32 " uses unsupported protocol major %u", target, caps.major);
    return false;
  }
  if ((caps.flags & CAP_ITEM_QUERY) == 0) {
    ESP_LOGW(TAG, "Controller %" PRIu32 " does not advertise itemQuery", target);
    return false;
  }
  uint16_t subj = 0;
  if (!encodeItemAddress(item, subitem, subj)) {
    return false;
  }
  uint8_t data[ITEM_QUERY_DLC];
  encodeItemQuery(suffix, data);
  uint32_t id = 0;
  if (!encodeCanIdentifier(subj, target, itemQuery, false, id)) {
    return false;
  }
  return this->send_frame_(id, data, ITEM_QUERY_DLC);
}

bool LighthubComponent::request_capabilities(uint32_t target) {
  if (!valid_target(target)) {
    return false;
  }
  uint8_t data[CAPABILITIES_REQUEST_DLC] = {0};
  uint32_t id = 0;
  if (!encodeCanIdentifier(0, target, capabilities, false, id)) {
    return false;
  }
  return this->send_frame_(id, data, CAPABILITIES_REQUEST_DLC);
}

bool LighthubComponent::get_capabilities(uint8_t target, CapabilitiesInfo &out) const {
  if (target == 0) {
    return false;
  }
  for (const auto &entry : this->capabilities_cache_) {
    if (entry.valid && entry.device_id == target) {
      out = entry;
      return true;
    }
  }
  return false;
}

bool LighthubComponent::send_capabilities_response_() {
  if (this->controller_id_ == 0) {
    return false;
  }
  Capabilities caps{};
  caps.major = VERSION_MAJOR;
  caps.minor = VERSION_MINOR;
  // ESPHome acts as a protocol 1.1 heartbeat participant. It does not host LightHub
  // items or configuration yet, so server-side query/config flags are not advertised.
  caps.flags = CAP_UPTIME;
  uint8_t data[CAPABILITIES_RESPONSE_DLC];
  encodeCapabilities(caps, data);
  uint32_t id = 0;
  if (!encodeCanIdentifier(0, this->controller_id_, capabilities, true, id)) {
    return false;
  }
  return this->send_frame_(id, data, CAPABILITIES_RESPONSE_DLC);
}

bool LighthubComponent::send_heartbeat_(uint32_t now) {
  if (this->controller_id_ == 0) {
    return false;
  }
  const uint32_t uptime = now / 1000UL;
  uint8_t data[4];
  writeLe32(data, uptime);
  uint32_t id = 0;
  if (!encodeCanIdentifier(metricType::UpTime, this->controller_id_, metric, true, id)) {
    return false;
  }
  if (!this->send_frame_(id, data, sizeof(data))) {
    return false;
  }
  this->counters_.heartbeats++;
  return true;
}

void LighthubComponent::remember_capabilities_(uint8_t device, const Capabilities &caps, uint32_t now) {
  // Small fixed cache; identities and capabilities are never trusted from content alone.
  CapabilitiesInfo *slot = nullptr;
  for (auto &entry : this->capabilities_cache_) {
    if (entry.valid && entry.device_id == device) {
      slot = &entry;
      break;
    }
  }
  if (slot == nullptr) {
    for (auto &entry : this->capabilities_cache_) {
      if (!entry.valid) {
        slot = &entry;
        break;
      }
    }
  }
  if (slot == nullptr) {
    // Reuse the oldest entry once full.
    slot = &this->capabilities_cache_[0];
    for (auto &entry : this->capabilities_cache_) {
      if (now - entry.received_ms > now - slot->received_ms) {
        slot = &entry;
      }
    }
  }
  slot->device_id = device;
  slot->major = caps.major;
  slot->minor = caps.minor;
  slot->flags = caps.flags;
  slot->received_ms = now;
  slot->valid = true;
}

void LighthubComponent::process_frame_(const RxFrame &frame) {
  this->counters_.frames_rx++;

  if (frame.rtr) {
    // Protocol 1.1 replaces the unimplemented RTR status query with itemQuery.
    this->counters_.rtr_dropped++;
    return;
  }
  if (!frame.extended) {
    this->counters_.unsupported++;
    return;
  }

  CanIdentifier id{};
  if (!decodeCanIdentifier(frame.id, id)) {
    this->counters_.malformed++;
    return;
  }

  switch (id.type) {
    case itemCommand: {
      if (!id.status) {
        // Commands from CAN are not applied as local LightHub items in the ESPHome component.
        return;
      }
      if (frame.dlc != 8) {
        this->counters_.malformed++;
        return;
      }
      if (id.device == 0) {
        this->counters_.malformed++;
        return;
      }
      ItemCommandPayload payload{};
      if (!decodeItemCommand(frame.data.data(), frame.dlc, payload) || payload.argType >= STORAGE_STRING) {
        this->counters_.malformed++;
        return;
      }
      uint16_t item = 0;
      uint8_t subitem = 0;
      decodeItemAddress(id.subj, item, subitem);
      if (item == 0) {
        this->counters_.malformed++;
        return;
      }
      ESP_LOGD(TAG, "Status controller=%u item=%u sub=%u suffix=%u cmd=%u type=%u raw=0x%08" PRIX32,
               id.device, item, subitem, payload.suffixCode, payload.cmdCode, payload.argType, payload.parameter);
      StatusEvent event{};
      event.source_device = id.device;
      event.item = item;
      event.subitem = subitem;
      event.suffix = payload.suffixCode;
      event.command = payload.cmdCode;
      event.arg_type = payload.argType;
      event.cmd_effect = payload.cmdEffect;
      event.cmd_param = payload.cmdParam;
      event.parameter = payload.parameter;
      this->counters_.status_events++;
      for (auto *listener : this->listeners_) {
        if (listener != nullptr) {
          listener->on_lighthub_status(event);
        }
      }
      return;
    }
    case itemQuery: {
      if (id.status || frame.dlc != ITEM_QUERY_DLC) {
        this->counters_.malformed++;
        return;
      }
      // No local LightHub item store on the ESPHome node.
      if (this->controller_id_ == 0 || id.device != this->controller_id_) {
        this->counters_.wrong_target++;
        return;
      }
      this->counters_.unsupported++;
      return;
    }
    case capabilities: {
      if (!id.status) {
        if (id.subj != 0 || !isValidCapabilitiesRequest(frame.data.data(), frame.dlc)) {
          this->counters_.malformed++;
          return;
        }
        if (this->controller_id_ == 0 || id.device != this->controller_id_) {
          this->counters_.wrong_target++;
          return;
        }
        this->counters_.capability_requests++;
        this->send_capabilities_response_();
        return;
      }
      if (id.device == 0 || id.subj != 0 || frame.dlc != CAPABILITIES_RESPONSE_DLC) {
        this->counters_.malformed++;
        return;
      }
      Capabilities caps{};
      if (!decodeCapabilities(frame.data.data(), frame.dlc, caps)) {
        this->counters_.malformed++;
        return;
      }
      this->counters_.capability_responses++;
      this->remember_capabilities_(id.device, caps, millis());
      ESP_LOGD(TAG, "Controller %u reports capabilities %u.%u flags=0x%08" PRIX32, id.device, caps.major,
               caps.minor, caps.flags);
      return;
    }
    case metric: {
      if (!id.status || frame.dlc != 4 || id.subj != metricType::UpTime) {
        return;
      }
      // Uptime heartbeat is observed but device-online triggers are not implemented in this stage.
      return;
    }
    default:
      this->counters_.unsupported++;
      return;
  }
}

}  // namespace esphome::lighthub
