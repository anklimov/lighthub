#pragma once

#include <cmath>
#include <cstdint>
#include <limits>

#include "esphome/core/hal.h"
#include "lighthub.h"

namespace esphome::lighthub {

inline bool decode_numeric_value(uint8_t arg_type, uint32_t parameter, NumericType type, float &out) {
  bool type_matches = false;
  switch (type) {
    case VALUE_AUTO:
      type_matches = true;
      break;
    case VALUE_TENS:
      type_matches = arg_type == STORAGE_TENS;
      break;
    case VALUE_FLOAT:
      type_matches =
          arg_type == STORAGE_FLOAT || arg_type == STORAGE_FLOAT_CELSIUS || arg_type == STORAGE_FLOAT_FARENHEIT;
      break;
    case VALUE_CELSIUS:
      type_matches = arg_type == STORAGE_FLOAT_CELSIUS;
      break;
    case VALUE_FAHRENHEIT:
      type_matches = arg_type == STORAGE_FLOAT_FARENHEIT;
      break;
    case VALUE_INT32:
      type_matches = arg_type == STORAGE_INT32;
      break;
    case VALUE_UINT32:
      type_matches = arg_type == STORAGE_UINT32;
      break;
    case VALUE_PERCENTS255:
      type_matches = arg_type == STORAGE_PERCENTS255;
      break;
  }
  if (!type_matches || !decodeScalarParameter(arg_type, parameter, out)) {
    return false;
  }
  return std::isfinite(out);
}

inline bool encode_numeric_value(NumericType type, float value, uint8_t &arg_type, uint32_t &parameter) {
  if (!std::isfinite(value)) {
    return false;
  }
  switch (type) {
    case VALUE_TENS: {
      const double scaled = static_cast<double>(value) * static_cast<double>(TENS_SCALE);
      if (scaled < static_cast<double>(std::numeric_limits<int32_t>::min()) ||
          scaled > static_cast<double>(std::numeric_limits<int32_t>::max())) {
        return false;
      }
      arg_type = STORAGE_TENS;
      parameter = int32ToBits(static_cast<int32_t>(std::llround(scaled)));
      return true;
    }
    case VALUE_FLOAT:
    case VALUE_CELSIUS:
    case VALUE_FAHRENHEIT:
      arg_type = type == VALUE_CELSIUS ? STORAGE_FLOAT_CELSIUS :
                 type == VALUE_FAHRENHEIT ? STORAGE_FLOAT_FARENHEIT : STORAGE_FLOAT;
      parameter = floatToBits(value);
      return true;
    case VALUE_INT32: {
      if (value < -2147483648.0f || value >= 2147483648.0f) {
        return false;
      }
      arg_type = STORAGE_INT32;
      parameter = int32ToBits(static_cast<int32_t>(std::llround(static_cast<double>(value))));
      return true;
    }
    case VALUE_UINT32: {
      if (value < 0.0f || static_cast<double>(value) > 4294967295.0) {
        return false;
      }
      arg_type = STORAGE_UINT32;
      parameter = static_cast<uint32_t>(std::llround(static_cast<double>(value)));
      return true;
    }
    case VALUE_PERCENTS255: {
      if (value < 0.0f || value > 255.0f) {
        return false;
      }
      arg_type = STORAGE_PERCENTS255;
      parameter = static_cast<uint8_t>(std::llround(static_cast<double>(value)));
      return true;
    }
    case VALUE_AUTO:
    default:
      return false;
  }
}

/** Legacy ST_RGB / ST_RGBW parameter: bytes are b, g, r, w. */
inline bool decode_rgb_value(uint8_t arg_type, uint32_t parameter, uint8_t &red, uint8_t &green, uint8_t &blue) {
  if (arg_type != STORAGE_RGB && arg_type != STORAGE_RGBW) {
    return false;
  }
  blue = static_cast<uint8_t>(parameter & 0xFFU);
  green = static_cast<uint8_t>((parameter >> 8) & 0xFFU);
  red = static_cast<uint8_t>((parameter >> 16) & 0xFFU);
  return true;
}

inline uint32_t encode_rgb_value(uint8_t red, uint8_t green, uint8_t blue) {
  return static_cast<uint32_t>(blue) | (static_cast<uint32_t>(green) << 8) | (static_cast<uint32_t>(red) << 16);
}

/** ST_HS / ST_HSV255 share s in byte 1 and h9/colorTemp7 in bytes 2..3.
 * Keep chroma separate from brightness: ESPHome normalizes RGB to a peak of 1. */
inline bool decode_hs_color(uint32_t parameter, float &red, float &green, float &blue) {
  const uint8_t saturation = static_cast<uint8_t>((parameter >> 8) & 0xFFU);
  const uint16_t hue = static_cast<uint16_t>((parameter >> 16) & 0x1FFU);
  if (saturation > 100 || hue > 365) {
    return false;
  }
  const float c = static_cast<float>(saturation) / 100.0f;
  const float sector = static_cast<float>(hue % 360) / 60.0f;
  const int index = static_cast<int>(sector) % 6;
  const float x = c * (1.0f - std::fabs(std::fmod(sector, 2.0f) - 1.0f));
  const float m = 1.0f - c;
  float rf = 0.0f;
  float gf = 0.0f;
  float bf = 0.0f;
  switch (index) {
    case 0: rf = c; gf = x; break;
    case 1: rf = x; gf = c; break;
    case 2: gf = c; bf = x; break;
    case 3: gf = x; bf = c; break;
    case 4: rf = x; bf = c; break;
    default: rf = c; bf = x; break;
  }
  red = rf + m;
  green = gf + m;
  blue = bf + m;
  return true;
}

inline bool decode_hsv255_value(uint8_t arg_type, uint32_t parameter, uint8_t &red, uint8_t &green, uint8_t &blue) {
  float r, g, b;
  if (arg_type != STORAGE_HSV255 || !decode_hs_color(parameter, r, g, b))
    return false;
  const uint8_t value = static_cast<uint8_t>(parameter);
  red = static_cast<uint8_t>(std::lround(r * value));
  green = static_cast<uint8_t>(std::lround(g * value));
  blue = static_cast<uint8_t>(std::lround(b * value));
  return true;
}

/** Encode the light's normalized RGB and effective level without quantizing dim colors first. */
inline uint32_t encode_hsv255_value(float red, float green, float blue, float level) {
  const float peak = std::fmax(red, std::fmax(green, blue));
  const float delta = peak - std::fmin(red, std::fmin(green, blue));
  uint32_t hue = 0;
  uint32_t saturation = 0;
  if (delta > 0) {
    float sector;
    if (peak == red)
      sector = (green - blue) / delta;
    else if (peak == green)
      sector = 2.0f + (blue - red) / delta;
    else
      sector = 4.0f + (red - green) / delta;
    hue = (std::lround(sector * 60.0f) + 360) % 360;
    saturation = std::lround(delta * 100.0f / peak);
  }
  return (hue << 16) | (saturation << 8) | static_cast<uint32_t>(std::lround(peak * level * 255.0f));
}

inline bool command_to_bool(uint8_t command, bool &state) {
  switch (command) {
    case COMMAND_ON:
    case COMMAND_XON:
    case COMMAND_AUTO:
    case COMMAND_FAN_ONLY:
    case COMMAND_HEAT_COOL:
    case COMMAND_HEAT:
    case COMMAND_COOL:
    case COMMAND_DRY:
      state = true;
      return true;
    case COMMAND_OFF:
    case COMMAND_HALT:
      state = false;
      return true;
    default:
      return false;
  }
}

/** Common explicit item mapping and freshness boundary for ESPHome entities. */
class LighthubItemListener : public LighthubListener {
 public:
  void set_parent(LighthubComponent *parent) { this->parent_ = parent; }
  void set_controller_id(uint8_t controller_id) { this->controller_id_ = controller_id; }
  void set_item_id(uint16_t item_id) { this->item_id_ = item_id; }
  void set_subitem(uint8_t subitem) { this->subitem_ = subitem; }
  void set_require_fresh_status(bool value) { this->require_fresh_status_ = value; }
  void add_stale_callback(std::function<void()> cb) { this->stale_callbacks_.push_back(cb); }
  void set_suffix_filter(bool enabled, uint8_t suffix) {
    this->suffix_filter_enabled_ = enabled;
    this->suffix_filter_ = suffix;
  }

  void setup_binding() {
    if (this->parent_ != nullptr) {
      this->parent_->add_listener(this);
    }
  }

  void on_lighthub_status(const StatusEvent &event) override {
    if (this->parent_ == nullptr || event.source_device != this->controller_id_ || event.item != this->item_id_ ||
        event.subitem != this->subitem_) {
      return;
    }
    if (this->suffix_filter_enabled_ && event.suffix != this->suffix_filter_) {
      return;
    }
    if (!this->handle_status(event)) {
      return;
    }
    this->last_status_ms_ = event.received_ms;
    this->has_seen_status_ = true;
    this->stale_ = false;
  }

  void on_lighthub_reset(uint8_t device) override {
    if (!this->stale_ && (device == 0 || device == this->controller_id_)) {
      this->stale_ = true;
      this->handle_stale();
      for (auto &callback : this->stale_callbacks_)
        callback();
    }
  }

  void on_lighthub_poll(uint32_t now) override {
    if (this->parent_ == nullptr || !this->has_seen_status_ || this->stale_) {
      return;
    }
    const uint32_t timeout = this->parent_->get_status_timeout_ms();
    if (timeout != 0 && now - this->last_status_ms_ > timeout) {
      this->on_lighthub_reset(this->controller_id_);
    }
  }

  bool has_fresh_status() const {
    if (!this->has_seen_status_ || this->stale_)
      return false;
    const uint32_t timeout = this->parent_->get_status_timeout_ms();
    return timeout == 0 || millis() - this->last_status_ms_ <= timeout;
  }

 protected:
  bool can_write_() const {
    if (!this->parent_)
      return false;
    if (!this->require_fresh_status_)
      return true;
    const auto *device = this->parent_->get_device(this->controller_id_);
    if (this->has_fresh_status() && (!device || device->online(millis())))
      return true;
    this->parent_->command_failed(this->controller_id_, this->item_id_);
    return false;
  }

  virtual bool handle_status(const StatusEvent &event) = 0;
  virtual void handle_stale() {}

  LighthubComponent *parent_{nullptr};
  uint8_t controller_id_{0};
  uint16_t item_id_{0};
  uint8_t subitem_{63};
  uint8_t suffix_filter_{0};
  bool suffix_filter_enabled_{false};
  bool require_fresh_status_{false};
  bool has_seen_status_{false};
  bool stale_{true};
  uint32_t last_status_ms_{0};
  std::vector<std::function<void()>> stale_callbacks_;
};

}  // namespace esphome::lighthub
