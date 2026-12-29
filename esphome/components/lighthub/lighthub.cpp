#include "lighthub.h"
#include "lighthub_entity.h"

#include <algorithm>
#include <cinttypes>
#include <cmath>
#include <cstring>
#ifdef USE_ESP32
#include <esp_system.h>
#include <esp_timer.h>
#endif

#ifdef USE_LIGHT
#include "esphome/components/light/light_state.h"
#endif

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
#ifndef LIGHTHUB_RADIO_ONLY
  if (this->canbus_ == nullptr) {
    ESP_LOGE(TAG, "No CAN bus configured");
    this->mark_failed();
    return;
  }
  this->canbus_->add_frame_callback([this](const canbus::CanFrame &frame) { this->on_can_frame_(frame); });
#endif
#ifdef USE_LIGHTHUB_RADIO
  this->setup_radio_();
#endif
  const uint32_t now = millis();
  this->last_poll_ms_ = now;
  this->last_heartbeat_ms_ = now;
  this->announcing_ = true;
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
#ifndef LIGHTHUB_RADIO_ONLY
  if (!this->canbus_)
    return;
  const bool off = this->canbus_->get_status().bus_off;
  if (off != this->bus_off_) {
    this->bus_off_ = off;
    this->rx_count_ = this->rx_head_ = this->rx_tail_ = 0;
    this->lookups_ = {};
    if (off) {
      this->counters_.bus_off++;
      this->confirmed_ = false;
      this->assignment_pending_ = false;
#ifdef USE_LIGHTHUB_RADIO
      for (auto &peer : this->peers_) {
        peer.pending = false;
        peer.count = 0;
      }
#endif
      this->announcing_ = true;
      for (auto &item : this->locals_)
        item.reported_valid = false;
      this->invalidate_(0);
      this->publish_device_changes_(millis());
    }
  }
  if (off)
    return;
#endif

  // Bounded per-loop work keeps the component loop non-blocking.
  for (size_t i = 0; i < 8 && this->rx_count_ > 0; ++i) {
    RxFrame frame = this->rx_queue_[this->rx_head_];
    this->rx_head_ = (this->rx_head_ + 1) % RX_QUEUE_SIZE;
    this->rx_count_--;
#ifdef USE_LIGHTHUB_RADIO
    if (!this->forward_can_(frame))
      continue;
#endif
    this->process_frame_(frame);
  }
#ifdef USE_LIGHTHUB_RADIO
  this->poll_radio_();
#endif

  const uint32_t now = millis();
  if (now - this->last_poll_ms_ >= 1000) {
    this->last_poll_ms_ = now;
    for (auto &entry : this->capabilities_cache_) {
      if (entry.valid && now - entry.received_ms >= CAPABILITIES_TTL_MS)
        entry.valid = false;
    }
    for (auto &entry : this->lookups_) {
      if (now - entry.received_ms >= 5000)
        entry.mac = 0;
    }
    for (auto *listener : this->listeners_) {
      if (listener != nullptr) {
        listener->on_lighthub_poll(now);
      }
    }
  }

  for (auto &device : this->devices_) {
    if (device.seen && !device.online(now))
      this->invalidate_(device.id);
  }
  if (this->local_mac_ && !this->local_conflict_ &&
      (this->announcing_ || now - this->last_announcement_ms_ >= 300000)) {
    this->announcing_ = false;
    this->last_announcement_ms_ = now;
    this->announce_();
  }
  this->poll_local_statuses_();
  this->publish_device_changes_(now);
  // Drain earlier replies before opening a new capability probe.
  if (!this->rx_count_)
    this->poll_refresh_(now);
  if (this->controller_id_ != 0 && this->heartbeat_interval_ms_ != 0 &&
      now - this->last_heartbeat_ms_ >= this->heartbeat_interval_ms_) {
    this->last_heartbeat_ms_ = now;
    this->send_heartbeat_(now);
  }
}

#ifndef LIGHTHUB_RADIO_ONLY
void LighthubComponent::on_can_frame_(const canbus::CanFrame &frame) {
  this->counters_.frames_rx++;
#ifdef USE_CANBUS_FD
  if (frame.fd) {
    this->counters_.unsupported++;
    return;
  }
#endif
  if (frame.remote_transmission_request) {
    this->counters_.rtr_dropped++;
    return;
  }
  if (!frame.use_extended_id) {
    this->counters_.unsupported++;
    return;
  }
  RxFrame queued{};
  queued.dlc = frame.can_data_length_code;
  if (queued.dlc > queued.data.size() || !decodeCanIdentifier(frame.can_id, queued.id)) {
    this->counters_.malformed++;
    return;
  }
  // Never let config/OTA bursts consume the RX ring.
  const auto &id = queued.id;
#ifdef USE_LIGHTHUB_RADIO
  const bool routed = (id.type == lookupMAC || (id.device && (id.type == itemCommand || id.type == itemQuery ||
                        (id.type == metric && (id.subj == UpTime || id.subj == FreeHeap)))));
#else
  constexpr bool routed = false;
#endif
  if (!(routed || (id.type == itemCommand && (id.status || (id.device && id.device == this->controller_id_))) ||
         id.type == capabilities ||
         (id.type == itemQuery && !id.status && this->find_local_(id)) ||
         (id.type == lookupMAC && (this->local_mac_ || !this->devices_.empty() || !this->discovery_callbacks_.empty())) ||
        (id.type == metric && id.status && (id.subj == UpTime || id.subj == FreeHeap) &&
         this->find_device_(id.device) != nullptr))) {
    this->counters_.filtered++;
    return;
  }
  queued.received_ms = millis();
  queued.data_len = queued.dlc;
  std::memcpy(queued.data.data(), frame.data, queued.dlc);
  if (!this->enqueue_rx_(queued)) {
    this->counters_.rx_queue_dropped++;
  }
}
#endif

bool LighthubComponent::enqueue_rx_(const RxFrame &frame) {
  if (this->rx_count_ >= RX_QUEUE_SIZE) {
    return false;
  }
  this->rx_queue_[this->rx_tail_] = frame;
  this->rx_tail_ = (this->rx_tail_ + 1) % RX_QUEUE_SIZE;
  this->rx_count_++;
  return true;
}

bool LighthubComponent::can_available_() const {
#ifndef LIGHTHUB_RADIO_ONLY
  return this->canbus_ && !this->bus_off_ && !this->canbus_->get_status().bus_off;
#else
  return false;
#endif
}

bool LighthubComponent::transport_available() const {
#ifdef LIGHTHUB_RADIO_ONLY
  return !this->peers_.empty() && this->session_connected(this->peers_.front().id);
#elif defined(USE_LIGHTHUB_RADIO)
  if (this->can_available_())
    return true;
  for (const auto &peer : this->peers_)
    if (this->session_connected(peer.id))
      return true;
  return false;
#else
  return this->can_available_();
#endif
}

bool LighthubComponent::send_frame_(uint32_t id, const uint8_t *data, uint8_t dlc) {
  Frame out{};
  if (!this->local_conflict_ && this->transport_available() && dlc <= 8 && decodeCanIdentifier(id, out.id)) {
    out.dlc = out.data_len = dlc;
    std::memcpy(out.data.data(), data, dlc);
#ifdef USE_LIGHTHUB_RADIO
    return this->originate_(out);
#else
    return this->send_can_(out);
#endif
  }
  this->counters_.tx_errors++;
  return false;
}

bool LighthubComponent::send_can_(const Frame &out) {
#ifndef LIGHTHUB_RADIO_ONLY
  if (!this->can_available_() || out.rtr || out.dlc > 8 || out.dlc != out.data_len)
    return false;
  canbus::CanFrame frame{};
  frame.use_extended_id = true;
  frame.can_id = out.identifier();
  frame.can_data_length_code = out.dlc;
  std::memcpy(frame.data, out.data.data(), out.dlc);
  const canbus::Error error = this->canbus_->send_data(frame);
  if (error != canbus::ERROR_OK) {
    this->counters_.tx_errors++;
    ESP_LOGW(TAG, "CAN TX rejected: error=%u", static_cast<unsigned>(error));
    return false;
  }
  this->counters_.frames_tx++;
  return true;
#else
  (void) out;
  return false;
#endif
}

bool LighthubComponent::send_command(uint32_t target, uint32_t item, uint32_t subitem, uint32_t suffix,
                                     uint32_t command, uint32_t arg_type, uint32_t parameter, uint8_t cmd_effect,
                                     uint8_t cmd_param) {
  if (this->try_command_(target, item, subitem, suffix, command, arg_type, parameter, cmd_effect, cmd_param))
    return true;
  this->command_failed(target, item);
  return false;
}

void LighthubComponent::command_failed(uint32_t target, uint32_t item) {
  if (!this->reporting_failure_) {
    this->reporting_failure_ = true;
    for (auto &callback : this->command_failed_callbacks_)
      callback(target, item);
    this->reporting_failure_ = false;
  }
}

bool LighthubComponent::try_command_(uint32_t target, uint32_t item, uint32_t subitem, uint32_t suffix,
                                     uint32_t command, uint32_t arg_type, uint32_t parameter, uint8_t cmd_effect,
                                     uint8_t cmd_param) {
  if (!valid_target(target) || !valid_address(item, subitem, suffix) || this->blocked_(target)) {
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
  if (!valid_target(target) || !valid_address(item, subitem, suffix) || this->blocked_(target)) {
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
  if (!valid_target(target) || this->blocked_(target)) {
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
    if (entry.valid && entry.device_id == target && millis() - entry.received_ms < CAPABILITIES_TTL_MS) {
      out = entry;
      return true;
    }
  }
  return false;
}

bool LighthubComponent::has_capability(uint32_t device, uint32_t mask) const {
  CapabilitiesInfo caps;
  return device <= UINT8_MAX && mask != 0 && this->get_capabilities(device, caps) &&
         caps.major == VERSION_MAJOR && (caps.flags & mask) == mask;
}

bool LighthubComponent::refresh(uint32_t target, uint32_t item, uint32_t suffix) {
  if (!valid_target(target) || !valid_address(item, 63, suffix) || suffix > SUFFIX_SET ||
      !this->route_available(target))
    return false;
  Refresh *free = nullptr;
  for (auto &read : this->refreshes_) {
    if (read.device == target && read.item == item && read.suffix == suffix)
      return true;
    if (!read.device && !free)
      free = &read;
  }
  if (!free) {
    this->counters_.refresh_dropped++;
    return false;
  }
  *free = {static_cast<uint8_t>(target), static_cast<uint16_t>(item), static_cast<uint8_t>(suffix)};
  return true;
}

void LighthubComponent::poll_refresh_(uint32_t now) {
  // One outgoing read per 100 ms. A capability probe serves all pending items on that controller.
  if (now - this->last_read_ms_ < 100)
    return;
  for (auto &read : this->refreshes_) {
    if (!read.device)
      continue;
    if (!read.waiting) {
      const auto target = read.device;
      const bool sent = this->request_capabilities(target);
      this->last_read_ms_ = now;
      for (auto &pending : this->refreshes_) {
        if (pending.device == target && !pending.waiting) {
          pending.waiting = sent;
          pending.started_ms = now;
          if (!sent)
            pending.device = 0;
        }
      }
      return;
    }
    CapabilitiesInfo caps;
    if (now - read.started_ms >= 1500) {
      read.device = 0;
      continue;
    }
    if (!read.answered || !this->get_capabilities(read.device, caps))
      continue;
    const uint8_t target = read.device;
    read.device = 0;
    if (caps.major == VERSION_MAJOR && (caps.flags & CAP_ITEM_QUERY)) {
      this->send_item_query(target, read.item, 63, read.suffix);
      this->last_read_ms_ = now;
      return;
    }
  }
}

bool LighthubComponent::send_capabilities_response_() {
  if (this->controller_id_ == 0) {
    return false;
  }
  Capabilities caps{};
  caps.major = VERSION_MAJOR;
  caps.minor = VERSION_MINOR;
  caps.flags = this->heartbeat_interval_ms_ ? static_cast<uint32_t>(CAP_UPTIME) : 0U;
  if (!this->locals_.empty())
    caps.flags |= CAP_ITEM_QUERY;
  if (this->local_mac_)
    caps.flags |= CAP_LOOKUP_CLIENT;
  uint8_t data[CAPABILITIES_RESPONSE_DLC];
  encodeCapabilities(caps, data);
  uint32_t id = 0;
  if (!encodeCanIdentifier(0, this->controller_id_, capabilities, true, id)) {
    return false;
  }
  return this->send_frame_(id, data, CAPABILITIES_RESPONSE_DLC);
}

void LighthubComponent::announce_() {
  uint8_t mac[6], data[8];
  for (size_t i = 0; i < sizeof(mac); ++i)
    mac[i] = this->local_mac_ >> (8 * (5 - i));
  // Discovery profile 2: ESPHome application, no CAN bootloader.
  encodeLookupRequest(mac, {2, LookupMode::App, false}, data);
  uint32_t id;
  this->assignment_pending_ = encodeCanIdentifier(0, 0, lookupMAC, false, id) &&
                              this->send_frame_(id, data, sizeof(data));
  if (this->assignment_pending_)
    this->counters_.announcements++;
}

bool LighthubComponent::send_heartbeat_(uint32_t now) {
  if (this->controller_id_ == 0) {
    return false;
  }
#ifdef USE_ESP32
  (void) now;
  const uint32_t uptime = esp_timer_get_time() / 1000000ULL;
#else
  const uint32_t uptime = now / 1000UL;
#endif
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
#ifdef USE_ESP32
  writeLe32(data, esp_get_free_heap_size());
  if (encodeCanIdentifier(FreeHeap, this->controller_id_, metric, true, id))
    this->send_frame_(id, data, sizeof(data));
#endif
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

const DeviceInfo *LighthubComponent::get_device(uint32_t device) const {
  for (const auto &entry : this->devices_) {
    if (entry.id == device)
      return &entry;
  }
  return nullptr;
}

bool LighthubComponent::device_online(uint32_t device) const {
  auto *entry = this->get_device(device);
  return entry && entry->online(millis());
}

bool LighthubComponent::route_available(uint32_t device) const {
  if (!device || device > UINT8_MAX || device == this->controller_id_ || !this->transport_available() ||
      this->blocked_(device))
    return false;
#ifdef USE_LIGHTHUB_RADIO
  return this->available_radio_(device);
#else
  return true;
#endif
}

bool LighthubComponent::device_in_app(uint32_t device) const {
  auto *entry = this->get_device(device);
  return entry && entry->online(millis()) && entry->mode_known && !entry->blocked();
}

void LighthubComponent::notify_device_(DeviceEvent event, uint8_t device) {
  for (auto &callback : this->device_callbacks_)
    callback(event, device);
}

void LighthubComponent::publish_device_changes_(uint32_t now) {
  for (auto &device : this->devices_) {
    const bool online = device.online(now);
    if (online != device.reported_online) {
      device.reported_online = online;
      this->notify_device_(online ? DeviceEvent::ONLINE : DeviceEvent::OFFLINE, device.id);
    }
    const int mode = device.mode_known ? static_cast<int>(device.lookup.mode) : -1;
    if (mode != device.reported_mode) {
      device.reported_mode = mode;
      this->notify_device_(DeviceEvent::MODE_CHANGE, device.id);
    }
  }
}

DeviceInfo *LighthubComponent::find_device_(uint8_t device) {
  for (auto &entry : this->devices_) {
    if (entry.id == device)
      return &entry;
  }
  return nullptr;
}

LighthubComponent::LocalItem *LighthubComponent::find_local_(const CanIdentifier &id) {
  if (!this->controller_id_ || id.device != this->controller_id_ || (id.subj & 63) != 63)
    return nullptr;
  for (auto &entry : this->locals_) {
    if (entry.item_id == (id.subj >> 6)) {
      return &entry;
    }
  }
  return nullptr;
}

bool LighthubComponent::encode_number_(NumericType type, float value, ItemCommandPayload &out) {
  out.suffixCode = SUFFIX_SET;
  return encode_numeric_value(type, value, out.argType, out.parameter);
}

bool LighthubComponent::decode_number_(NumericType type, const ItemCommandPayload &in, float &value) {
  return in.cmdCode == COMMAND_VOID && in.suffixCode == SUFFIX_SET &&
         decode_numeric_value(in.argType, in.parameter, type, value);
}

void LighthubComponent::report_local_sensor_(uint16_t item_id, float value, NumericType type) {
  ItemCommandPayload status{};
  if (!encode_numeric_value(type, value, status.argType, status.parameter))
    return;
  status.suffixCode = SUFFIX_VAL;
  if (this->send_local_status_(item_id, status)) {
    ESP_LOGD(TAG, "Local sensor %u:%u queued /val=%.2f", this->controller_id_, item_id, value);
  } else {
    ESP_LOGW(TAG, "Local sensor %u:%u: status was not queued", this->controller_id_, item_id);
  }
}

bool LighthubComponent::report_status(uint32_t item, uint32_t suffix, uint32_t command, uint32_t type,
                                      uint32_t parameter, uint8_t effect, uint8_t param) {
  if (!valid_address(item, 63, suffix) || type >= STORAGE_STRING || command > COMMAND_RESET ||
      (!command && !type) || (type >= STORAGE_FLOAT && type <= STORAGE_FLOAT_FARENHEIT &&
      !std::isfinite(bitsToFloat(parameter))) ||
      std::find(this->command_items_.begin(), this->command_items_.end(), item) == this->command_items_.end())
    return false;
  return this->send_local_status_(item, {static_cast<uint8_t>(command), static_cast<uint8_t>(type), effect,
                                         static_cast<uint8_t>(suffix), param, parameter});
}

bool LighthubComponent::send_local_status_(uint16_t item_id, const ItemCommandPayload &status) {
  if (this->controller_id_ == 0 || item_id == 0) {
    return false;
  }
  uint16_t subj = 0;
  if (!encodeItemAddress(item_id, 63, subj)) {
    return false;
  }
  uint8_t data[8];
  if (!encodeItemCommand(status, data)) {
    return false;
  }
  uint32_t id = 0;
  if (!encodeCanIdentifier(subj, this->controller_id_, itemCommand, true, id)) {
    return false;
  }
  return this->send_frame_(id, data, 8);
}

bool LighthubComponent::handle_rgb_(light::LightState *state, const ItemCommandPayload &payload, bool rgbw) {
#ifdef USE_LIGHT
  bool on = true;
  bool supported = true;
  float color_scale = 1.0f;
  int level = -1;  // A plain ON or HS update must preserve the previous /set brightness.
  auto call = state->make_call();
  if (payload.cmdCode == COMMAND_OFF || payload.cmdCode == COMMAND_HALT || payload.cmdCode == COMMAND_XOFF) {
    on = false;
  } else if (payload.cmdCode == COMMAND_TOGGLE) {
    on = !state->remote_values.is_on();
  } else {
    const bool power = payload.cmdCode == COMMAND_ON || payload.cmdCode == COMMAND_XON;
    const bool color = payload.cmdCode == COMMAND_RGB || payload.cmdCode == COMMAND_HSV ||
                       payload.cmdCode == COMMAND_VOID || power;
    uint8_t r, g, b;
    if (color && decode_rgb_value(payload.argType, payload.parameter, r, g, b)) {
      const int peak = std::max({r, g, b});
      const int white = rgbw && payload.argType == STORAGE_RGBW ? payload.parameter >> 24 : 0;
      level = std::max(peak, white);
      if (peak)
        call.set_rgb(r / float(peak), g / float(peak), b / float(peak));
      if (rgbw && level) {
        color_scale = peak / float(level);
        call.set_white(white / float(level));
      }
    } else if (color && (payload.argType == STORAGE_HS || payload.argType == STORAGE_HSV255)) {
      float red, green, blue;
      supported = decode_hs_color(payload.parameter, red, green, blue);
      // The master sends H,S with an unused V byte. Only a full HSV sets brightness.
      if (payload.argType == STORAGE_HSV255)
        level = static_cast<uint8_t>(payload.parameter);
      if (supported && level != 0)
        call.set_rgb(red, green, blue);
      if (rgbw && supported && level != 0) {
        call.set_white(0);
        call.set_color_brightness(1.0f);
      }
    } else if (payload.cmdCode == COMMAND_VOID && payload.suffixCode == SUFFIX_SET) {
      float value;
      supported = (payload.argType == STORAGE_INT32 || payload.argType == STORAGE_UINT32 ||
                   payload.argType == STORAGE_PERCENTS255 || payload.argType == STORAGE_TENS ||
                   payload.argType == STORAGE_FLOAT) &&
                  decode_numeric_value(payload.argType, payload.parameter, VALUE_AUTO, value) &&
                  value >= 0 && value <= 255;
      if (supported)
        level = std::lround(value);
      if (rgbw)
        color_scale = state->remote_values.get_color_brightness();
    } else {
      supported = power;
    }
  }
  if (!supported)
    return false;
  if (level > 0) {
    call.set_color_brightness(color_scale);
    call.set_brightness(level / 255.0f);
  }
  call.set_transition_length(0);
  call.set_state(on && level != 0);
  call.perform();
  return true;
#else
  (void) state;
  (void) payload;
  (void) rgbw;
  return false;
#endif
}

void LighthubComponent::register_local_rgb(uint16_t item_id, light::LightState *light, bool rgbw) {
#ifdef USE_LIGHT
  if (!light)
    return;
  this->locals_.push_back({item_id, [light, rgbw](ItemCommandPayload &status) {
    const auto &values = light->remote_values;
    // The master needs ON/OFF for /cmd and ST_HSV255 for Studio's /set templates.
    status.cmdCode = values.is_on() ? COMMAND_ON : COMMAND_OFF;
    if (rgbw) {
      const float level = values.get_brightness() * 255.0f;
      const float scale = level * values.get_color_brightness();
      status.argType = STORAGE_RGBW;
      status.parameter = encode_rgb_value(std::lround(values.get_red() * scale), std::lround(values.get_green() * scale),
                                          std::lround(values.get_blue() * scale)) |
                         (static_cast<uint32_t>(std::lround(values.get_white() * level)) << 24);
      return true;
    }
    status.argType = STORAGE_HSV255;
    status.parameter = encode_hsv255_value(values.get_red(), values.get_green(), values.get_blue(),
                                           values.get_brightness() * values.get_color_brightness());
    return true;
  }, [light, rgbw](const ItemCommandPayload &in) { return handle_rgb_(light, in, rgbw); }});
#else
  (void) item_id;
  (void) light;
  (void) rgbw;
#endif
}

void LighthubComponent::poll_local_statuses_() {
  for (auto &item : this->locals_) {
    ItemCommandPayload status{};
    if (!item.read(status)) {
      item.reported_valid = false;
      continue;
    }
    if (item.reported_valid && item.last.cmdCode == status.cmdCode && item.last.parameter == status.parameter)
      continue;
    item.last = status;
    item.reported_valid = true;  // No implicit retry.
    ESP_LOGD(TAG, "Local item %u: cmd=%u type=%u raw=0x%08" PRIX32, item.item_id, status.cmdCode,
             status.argType, status.parameter);
    if (!this->send_local_status_(item.item_id, status))
      ESP_LOGW(TAG, "Local item %u: status was not queued", item.item_id);
  }
}

bool LighthubComponent::blocked_(uint8_t device) const {
  const auto *entry = this->get_device(device);
  return this->local_conflict_ || (entry != nullptr && entry->blocked());
}

void LighthubComponent::invalidate_(uint8_t device) {
  for (auto &read : this->refreshes_) {
    if (device == 0 || read.device == device)
      read.device = 0;
  }
  for (auto &entry : this->capabilities_cache_) {
    if (device == 0 || entry.device_id == device)
      entry.valid = false;
  }
  for (auto &entry : this->devices_) {
    if (device == 0 || entry.id == device) {
      entry.seen = false;
      entry.has_heap = false;
      entry.has_uptime = false;
    }
  }
  for (auto *listener : this->listeners_) {
    if (listener != nullptr)
      listener->on_lighthub_reset(device);
  }
}

void LighthubComponent::observe_activity_(DeviceInfo &device, uint32_t received_ms) {
  device.seen = true;
  device.last_seen_ms = received_ms;
}

void LighthubComponent::observe_lookup_(const RxFrame &frame) {
  const auto &id = frame.id;
  if (id.status ? (id.device == 0 || frame.dlc != LOOKUP_MAC_DLC)
                : (id.device != 0 || id.subj != 0 || (frame.dlc != LOOKUP_MAC_DLC && frame.dlc != LOOKUP_EXTENDED_DLC))) {
    this->counters_.malformed++;
    return;
  }
  const uint64_t mac = frame.mac();
  if (mac == 0 || mac == 0xFFFFFFFFFFFFULL) {
    this->counters_.malformed++;
    return;
  }
  DiscoveryEvent event{mac, id.device, id.subj, false, {}};
  event.extended = decodeLookupInfo(frame.data.data(), frame.dlc, event.profile);
  if (id.status && this->local_mac_ && (id.device == this->controller_id_ || mac == this->local_mac_)) {
    if (id.device != this->controller_id_ || mac != this->local_mac_) {
      if (!this->local_conflict_) {
        this->local_conflict_ = true;
        this->counters_.conflicts++;
        this->invalidate_(0);
        this->notify_device_(DeviceEvent::CONFLICT, this->controller_id_);
        ESP_LOGE(TAG, "Local CAN ID %u conflicts with master assignment %u", this->controller_id_, id.device);
      }
    } else if (this->assignment_pending_ && frame.received_ms - this->last_announcement_ms_ < 5000) {
      this->assignment_pending_ = false;
      this->confirmed_ = true;
      this->config_crc_ = id.subj;
      // MAC-pinned panels ignore status until they see this assignment.
      for (auto &item : this->locals_)
        item.reported_valid = false;
      ESP_LOGD(TAG, "Master confirmed ID %u CRC=%04X", id.device, id.subj);
    }
    for (auto &callback : this->discovery_callbacks_)
      callback(event);
    return;
  }

  // The request has no address. Only the six MAC bytes correlate it with a
  // reply; the reply's subject is a CRC and can have any 16-bit value.
  auto *slot = &this->lookups_.front();
  for (auto &entry : this->lookups_) {
    if (entry.mac == mac) {
      slot = &entry;
      break;
    }
    if (!entry.mac) {
      slot = &entry;
      break;
    }
    if (frame.received_ms - entry.received_ms > frame.received_ms - slot->received_ms)
      slot = &entry;
  }
  if (!id.status) {
    slot->mac = mac;
    slot->received_ms = frame.received_ms;
    slot->extended = event.extended;
    slot->info = event.profile;
    for (auto &device : this->devices_) {
      if (device.mac != mac)
        continue;
      // Block a known identity immediately, before the master replies.
      device.identified = false;
      if (slot->extended && slot->info.mode != LookupMode::App) {
        device.lookup = slot->info;
        device.mode_known = true;
      }
      this->invalidate_(device.id);
    }
    for (auto &callback : this->discovery_callbacks_)
      callback(event);
    return;
  }

  const bool matched = slot->mac == mac && frame.received_ms - slot->received_ms < 5000;
  const auto *assigned = this->get_device(id.device);
  bool conflicting = assigned && assigned->mac && assigned->mac != mac;
  for (const auto &device : this->devices_) {
    if (device.mac == mac && device.id != id.device)
      conflicting = true;
  }
  for (auto &device : this->devices_) {
    if (device.id != id.device && device.mac != mac)
      continue;
    if (conflicting) {
      if (!device.conflict) {
        device.conflict = true;  // sticky: a second master must not undo the first conflict
        this->counters_.conflicts++;
        ESP_LOGE(TAG, "Controller %u: conflicting CAN ID/MAC assignment", device.id);
        this->invalidate_(device.id);
        this->notify_device_(DeviceEvent::CONFLICT, device.id);
      }
      continue;
    }
    if (device.conflict)
      continue;
    device.mac = mac;
    device.identified = true;
    device.config_crc = id.subj;
    if (matched && slot->extended) {
      device.lookup = slot->info;
      device.mode_known = true;
    } else if (!device.maintenance()) {
      device.mode_known = false;
    }
    this->invalidate_(device.id);
    if (matched)
      this->observe_activity_(device, slot->received_ms);
  }
  if (matched)
    slot->mac = 0;
  for (auto &callback : this->discovery_callbacks_)
    callback(event);
}

void LighthubComponent::process_frame_(const RxFrame &frame) {
  const auto &id = frame.id;
  if (this->local_conflict_)
    return;
  auto *device = this->find_device_(id.device);
  // A first heartbeat after a long loop stall cannot renew pre-outage items.
  if (device && device->seen && !device->online(frame.received_ms))
    this->invalidate_(device->id);

  switch (id.type) {
    case lookupMAC:
      this->observe_lookup_(frame);
      return;
    case itemQuery: {
      auto *local = this->find_local_(id);
      uint8_t suffix;
      ItemCommandPayload status{};
      if (!local || id.status || !decodeItemQuery(frame.data.data(), frame.dlc, suffix) ||
          suffix > SUFFIX_SET || !local->read(status) ||
          (suffix == SUFFIX_CMD && !status.cmdCode) || (suffix == SUFFIX_SET && !status.argType)) {
        this->counters_.unsupported++;
        return;
      }
      if (suffix)
        status.suffixCode = suffix;
      if (this->send_local_status_(local->item_id, status))
        this->counters_.query_answers++;
      return;
    }
    case itemCommand: {
      if (device && device->blocked())
        return;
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
      if (!id.status) {
        if (this->controller_id_ == 0 || id.device != this->controller_id_ || subitem != 63) {
          this->counters_.wrong_target++;
          return;
        }
        auto *local = this->find_local_(id);
        if (!local && std::find(this->command_items_.begin(), this->command_items_.end(), item) !=
                          this->command_items_.end()) {
          for (auto &callback : this->local_command_callbacks_)
            callback(item, payload);
          return;
        }
        if (!local || !local->write || !local->write(payload)) {
          this->counters_.unsupported++;
          return;
        }
        local->reported_valid = false;
        return;
      }
      ESP_LOGD(TAG, "Status controller=%u item=%u sub=%u suffix=%u cmd=%u type=%u raw=0x%08" PRIX32,
               id.device, item, subitem, payload.suffixCode, payload.cmdCode, payload.argType, payload.parameter);
      StatusEvent event{};
      event.received_ms = frame.received_ms;
      event.source_device = id.device;
      event.item = item;
      event.subitem = subitem;
      event.suffix = payload.suffixCode;
      event.command = payload.cmdCode;
      event.arg_type = payload.argType;
      event.cmd_effect = payload.cmdEffect;
      event.cmd_param = payload.cmdParam;
      event.parameter = payload.parameter;
      if (device)
        this->observe_activity_(*device, frame.received_ms);
      this->counters_.status_events++;
      for (auto *listener : this->listeners_) {
        if (listener != nullptr) {
          listener->on_lighthub_status(event);
        }
      }
      for (auto &callback : this->status_callbacks_)
        callback(event);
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
      if (device) {
        if (device->conflict)
          return;
        if (caps.major == VERSION_MAJOR && (caps.flags & CAP_OTA_BOOT) && !device->maintenance()) {
          device->mode_known = true;
          device->lookup.mode = LookupMode::Boot;
          this->invalidate_(device->id);
        }
        this->observe_activity_(*device, frame.received_ms);
        if (device->blocked())
          return;
      }
      this->remember_capabilities_(id.device, caps, frame.received_ms);
      for (auto &callback : this->capabilities_callbacks_)
        callback({id.device, caps.major, caps.minor, caps.flags, frame.received_ms, true});
      for (auto &read : this->refreshes_) {
        if (read.device == id.device && read.waiting)
          read.answered = true;
      }
      ESP_LOGD(TAG, "Controller %u reports capabilities %u.%u flags=0x%08" PRIX32, id.device, caps.major,
               caps.minor, caps.flags);
      return;
    }
    case metric: {
      if (frame.dlc != 4 || !device) {
        this->counters_.malformed++;
        return;
      }
      if (device->blocked())
        return;
      const uint32_t value = readLe32(frame.data.data());
      if (id.subj == UpTime) {
        const bool restarted = device->has_uptime && value < device->uptime;
        if (restarted)
          this->invalidate_(device->id);
        device->uptime = value;
        device->has_uptime = true;
        this->observe_activity_(*device, frame.received_ms);
        if (restarted)
          this->notify_device_(DeviceEvent::RESTART, device->id);
      } else {
        device->free_heap = value;
        device->has_heap = true;
        this->observe_activity_(*device, frame.received_ms);
      }
      for (auto &callback : this->metric_callbacks_)
        callback({id.device, id.subj, value});
      return;
    }
    default:
      this->counters_.unsupported++;
      return;
  }
}

}  // namespace esphome::lighthub
