#include "lighthub.h"
#include "lighthub_entity.h"

#include <algorithm>
#include <cinttypes>
#include <cmath>
#include <cstring>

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
  if (!this->canbus_)
    return;
  const bool off = this->canbus_->get_status().bus_off;
  if (off != this->bus_off_) {
    this->bus_off_ = off;
    this->rx_count_ = this->rx_head_ = this->rx_tail_ = 0;
    this->lookups_ = {};
    if (off) {
      this->counters_.bus_off++;
      for (auto &item : this->local_rgb_items_)
        item.reported_valid = false;
      this->invalidate_(0);
      this->publish_device_changes_(millis());
    }
  }
  if (off)
    return;

  // Bounded per-loop work keeps the component loop non-blocking.
  for (size_t i = 0; i < 8 && this->rx_count_ > 0; ++i) {
    const RxFrame frame = this->rx_queue_[this->rx_head_];
    this->rx_head_ = (this->rx_head_ + 1) % RX_QUEUE_SIZE;
    this->rx_count_--;
    this->process_frame_(frame);
  }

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
  this->poll_local_rgb_statuses_();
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
  // This client does not forward frames. Never let config/OTA bursts consume its RX ring.
  const auto &id = queued.id;
  if (!((id.type == itemCommand && (id.status || this->is_local_command_target_(id))) || id.type == capabilities ||
        (id.type == lookupMAC && !this->devices_.empty()) ||
        (id.type == metric && id.status && (id.subj == UpTime || id.subj == FreeHeap) &&
         this->find_device_(id.device) != nullptr))) {
    this->counters_.filtered++;
    return;
  }
  queued.received_ms = millis();
  std::memcpy(queued.data.data(), frame.data, queued.dlc);
  if (!this->enqueue_rx_(queued)) {
    this->counters_.rx_queue_dropped++;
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
  if (!this->transport_available() || id > 0x1FFFFFFFUL || dlc > canbus::CAN_MAX_DATA_LENGTH) {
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
  return device > 0 && device <= UINT8_MAX && this->transport_available() && !this->blocked_(device);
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

LighthubComponent::LocalRgbItem *LighthubComponent::find_local_rgb_(uint16_t item_id) {
  for (auto &entry : this->local_rgb_items_) {
    if (entry.item_id == item_id) {
      return &entry;
    }
  }
  return nullptr;
}

const LighthubComponent::LocalRgbItem *LighthubComponent::find_local_rgb_(uint16_t item_id) const {
  for (const auto &entry : this->local_rgb_items_) {
    if (entry.item_id == item_id) {
      return &entry;
    }
  }
  return nullptr;
}

bool LighthubComponent::is_local_command_target_(const CanIdentifier &id) const {
  if (this->controller_id_ == 0 || id.type != itemCommand || id.status || id.device != this->controller_id_ ||
      this->local_rgb_items_.empty()) {
    return false;
  }
  uint16_t item = 0;
  uint8_t subitem = 0;
  decodeItemAddress(id.subj, item, subitem);
  return item != 0 && subitem == 63 && this->find_local_rgb_(item) != nullptr;
}

void LighthubComponent::report_local_sensor_(uint16_t item_id, float value, bool celsius) {
  if (!std::isfinite(value))
    return;
  ItemCommandPayload status{};
  status.argType = celsius ? STORAGE_FLOAT_CELSIUS : STORAGE_FLOAT;
  status.suffixCode = SUFFIX_VAL;
  status.parameter = floatToBits(value);
  if (this->send_local_status_(item_id, status)) {
    ESP_LOGD(TAG, "Local sensor %u:%u queued /val=%.2f", this->controller_id_, item_id, value);
  } else {
    ESP_LOGW(TAG, "Local sensor %u:%u: status was not queued", this->controller_id_, item_id);
  }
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

void LighthubComponent::handle_local_command_(LocalRgbItem &item, const ItemCommandPayload &payload) {
#ifdef USE_LIGHT
  if (item.light == nullptr) {
    return;
  }
  ESP_LOGD(TAG, "Local RGB item %u: suffix=%u cmd=%u type=%u raw=0x%08" PRIX32,
           item.item_id, payload.suffixCode, payload.cmdCode, payload.argType, payload.parameter);
  auto *state = item.light;
  bool on = true;
  bool supported = true;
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
      level = std::max({r, g, b});
      if (level > 0)
        call.set_rgb(r / float(level), g / float(level), b / float(level));
    } else if (color && (payload.argType == STORAGE_HS || payload.argType == STORAGE_HSV255)) {
      float red, green, blue;
      supported = decode_hs_color(payload.parameter, red, green, blue);
      // The master sends H,S with an unused V byte. Only a full HSV sets brightness.
      if (payload.argType == STORAGE_HSV255)
        level = static_cast<uint8_t>(payload.parameter);
      if (supported && level != 0)
        call.set_rgb(red, green, blue);
    } else if (payload.cmdCode == COMMAND_VOID && payload.suffixCode == SUFFIX_SET) {
      float value;
      supported = (payload.argType == STORAGE_INT32 || payload.argType == STORAGE_UINT32 ||
                   payload.argType == STORAGE_PERCENTS255 || payload.argType == STORAGE_TENS ||
                   payload.argType == STORAGE_FLOAT) &&
                  decode_numeric_value(payload.argType, payload.parameter, VALUE_AUTO, value) &&
                  value >= 0 && value <= 255;
      if (supported)
        level = std::lround(value);
    } else {
      supported = power;
    }
  }
  if (!supported) {
    this->counters_.unsupported++;
    ESP_LOGD(TAG, "Local RGB item %u: unsupported command or value", item.item_id);
    return;
  }
  if (level > 0) {
    call.set_color_brightness(1.0f);
    call.set_brightness(level / 255.0f);
  }
  call.set_transition_length(0);
  call.set_state(on && level != 0);
  call.perform();
  // A repeated ON/OFF can resynchronize a master that missed the previous state.
  item.reported_valid = false;
#else
  (void) item;
  (void) payload;
#endif
}

void LighthubComponent::poll_local_rgb_statuses_() {
#ifdef USE_LIGHT
  for (auto &item : this->local_rgb_items_) {
    if (item.light == nullptr) {
      continue;
    }
    const auto &values = item.light->remote_values;
    const bool on = values.is_on();
    const uint32_t hsv = encode_hsv255_value(values.get_red(), values.get_green(), values.get_blue(),
                                            values.get_brightness() * values.get_color_brightness());
    if (item.reported_valid && item.reported_on == on && item.reported_hsv == hsv) {
      continue;
    }
    // Report local state changes (boot, incoming command, local UI) once. No retry loop.
    item.reported_valid = true;
    item.reported_on = on;
    item.reported_hsv = hsv;
    ESP_LOGD(TAG, "Local RGB item %u: %s HSV=%u,%u,%u", item.item_id, on ? "ON" : "OFF",
             unsigned(hsv >> 16), unsigned((hsv >> 8) & 255), unsigned(hsv & 255));
    // The master needs ON/OFF for /cmd and ST_HSV255 for Studio's /set templates.
    ItemCommandPayload status{};
    status.cmdCode = on ? COMMAND_ON : COMMAND_OFF;
    status.argType = STORAGE_HSV255;
    status.parameter = hsv;
    if (!this->send_local_status_(item.item_id, status)) {
      ESP_LOGW(TAG, "Local RGB item %u: status was not queued", item.item_id);
    }
  }
#endif
}

bool LighthubComponent::blocked_(uint8_t device) const {
  const auto *entry = this->get_device(device);
  return entry != nullptr && entry->blocked();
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
  uint64_t mac = 0;
  for (size_t i = 0; i < LOOKUP_MAC_DLC; ++i)
    mac = (mac << 8) | frame.data[i];
  if (mac == 0 || mac == 0xFFFFFFFFFFFFULL) {
    this->counters_.malformed++;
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
    slot->extended = decodeLookupInfo(frame.data.data(), frame.dlc, slot->info);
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
}

void LighthubComponent::process_frame_(const RxFrame &frame) {
  const auto &id = frame.id;
  auto *device = this->find_device_(id.device);
  // A first heartbeat after a long loop stall cannot renew pre-outage items.
  if (device && device->seen && !device->online(frame.received_ms))
    this->invalidate_(device->id);

  switch (id.type) {
    case lookupMAC:
      this->observe_lookup_(frame);
      return;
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
        auto *local = this->find_local_rgb_(item);
        if (local == nullptr) {
          this->counters_.unsupported++;
          return;
        }
        this->handle_local_command_(*local, payload);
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
        return;
      } else {
        device->free_heap = value;
        device->has_heap = true;
      }
      this->observe_activity_(*device, frame.received_ms);
      return;
    }
    default:
      this->counters_.unsupported++;
      return;
  }
}

}  // namespace esphome::lighthub
