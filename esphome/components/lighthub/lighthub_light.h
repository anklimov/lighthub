#pragma once

#include "esphome/core/defines.h"
#ifdef USE_LIGHT

#include <cmath>
#include <cstdint>

#include "esphome/components/light/light_output.h"
#include "esphome/components/light/light_state.h"
#include "esphome/core/component.h"
#include "esphome/core/log.h"
#include "lighthub_entity.h"

namespace esphome::lighthub {

/// Observed-state RGB light for a remote LightHub color channel.
class LighthubLight final : public light::LightOutput, public Component, public LighthubItemListener {
 public:
  void set_send_suffix(uint8_t suffix) { this->send_suffix_ = suffix; }
  void set_rgbw(bool enabled) { this->rgbw_ = enabled; }

  light::LightTraits get_traits() override {
    light::LightTraits traits;
    traits.set_supported_color_modes({this->rgbw_ ? light::ColorMode::RGB_WHITE : light::ColorMode::RGB});
    return traits;
  }

  void setup() override { this->setup_binding(); }

  void setup_state(light::LightState *state) override {
    this->state_ = state;
    this->confirmed_valid_ = true;
  }

  void loop() override {
    if (this->pending_apply_) {
      this->apply_confirmed_();
    }
  }

  void write_state(light::LightState *state) override {
    if (state != nullptr) {
      this->state_ = state;
    }
    if (state == nullptr || this->parent_ == nullptr) {
      return;
    }

    const bool on = state->current_values.is_on();
    bool queued = false;
    if (on) {
      float rf = 0.0f;
      float gf = 0.0f;
      float bf = 0.0f;
      float wf = 0.0f;
      if (this->rgbw_)
        state->current_values_as_rgbw(&rf, &gf, &bf, &wf);
      else
        state->current_values_as_rgb(&rf, &gf, &bf);
      uint8_t red = to_byte_(rf);
      uint8_t green = to_byte_(gf);
      uint8_t blue = to_byte_(bf);
      // LightHub CMD_ON on a black RGB channel selects white. Match that default
      // when HA asks to turn on without an explicit color.
      const uint32_t white = to_byte_(wf);
      if (red == 0 && green == 0 && blue == 0 && !white) {
        red = green = blue = 255;
      }
      queued = this->can_write_() &&
               this->parent_->send_command(this->controller_id_, this->item_id_, this->subitem_,
                                            this->send_suffix_, COMMAND_RGB, this->rgbw_ ? STORAGE_RGBW : STORAGE_RGB,
                                            encode_rgb_value(red, green, blue) | (white << 24));
    } else {
      queued = this->can_write_() &&
               this->parent_->send_command(this->controller_id_, this->item_id_, this->subitem_, SUFFIX_CMD,
                                           COMMAND_OFF, STORAGE_VOID, 0);
    }
    if (!queued) {
      ESP_LOGW(LH_TAG, "'%s': RGB command was not queued", LOG_STR_ARG(state->get_log_name()));
    }
    // Never keep the optimistic ESPHome state: the next status is authoritative.
    this->apply_confirmed_();
  }

 protected:
  static uint8_t to_byte_(float value) {
    if (!std::isfinite(value) || value <= 0.0f) {
      return 0;
    }
    if (value >= 1.0f) {
      return 255;
    }
    return static_cast<uint8_t>(std::lround(value * 255.0f));
  }

  light::LightColorValues confirmed_values_() const {
    const auto mode = this->rgbw_ ? light::ColorMode::RGB_WHITE : light::ColorMode::RGB;
    return light::LightColorValues(mode, this->on_ ? 1.0f : 0.0f, 1.0f, 1.0f,
                                   this->red_ / 255.0f, this->green_ / 255.0f, this->blue_ / 255.0f,
                                   this->white_ / 255.0f, 0.0f,
                                   1.0f, 1.0f);
  }

  void apply_confirmed_() {
    if (this->state_ == nullptr || !this->confirmed_valid_) {
      return;
    }
    // set_external_state declines while a write or transition is pending. Retry
    // from loop without issuing another CAN command.
    this->pending_apply_ = !this->state_->set_external_state(this->confirmed_values_());
  }

  bool handle_status(const StatusEvent &event) override {
    bool state = false;
    const bool has_state = command_to_bool(event.command, state);
    uint8_t red = 0;
    uint8_t green = 0;
    uint8_t blue = 0;
    bool has_color = decode_rgb_value(event.arg_type, event.parameter, red, green, blue) ||
                     decode_hsv255_value(event.arg_type, event.parameter, red, green, blue);
    if (event.arg_type == STORAGE_HS) {
      const uint8_t level = std::max({this->red_, this->green_, this->blue_});
      has_color = decode_hsv255_value(STORAGE_HSV255, (event.parameter & 0xFFFFFF00U) | level, red, green, blue);
    }
    if (!has_state && !has_color) {
      return false;
    }
    if (has_state) {
      this->on_ = state;
    }
    if (has_color) {
      this->red_ = red;
      this->green_ = green;
      this->blue_ = blue;
      this->white_ = this->rgbw_ && event.arg_type == STORAGE_RGBW ? event.parameter >> 24 : 0;
      if (!has_state) {
        if (event.command == COMMAND_RGB || event.command == COMMAND_HSV) {
          this->on_ = true;
        } else if (event.command == COMMAND_VOID) {
          this->on_ = red != 0 || green != 0 || blue != 0 || this->white_ != 0;
        }
      }
    }
    if (this->on_ && !this->white_ && !this->red_ && !this->green_ && !this->blue_ && event.command == COMMAND_ON) {
      this->red_ = this->green_ = this->blue_ = 255;
    }
    if (this->state_ != nullptr) {
      this->pending_apply_ = !this->state_->set_external_state(this->confirmed_values_());
    }
    return true;
  }

  void handle_stale() override {
    // Keep the last observed value visible; can_write_ blocks new commands.
    ESP_LOGW(LH_TAG, "RGB item %u/%u status is stale", this->controller_id_, this->item_id_);
  }

  light::LightState *state_{nullptr};
  uint8_t send_suffix_{SUFFIX_RGB};
  uint8_t red_{255};
  uint8_t green_{255};
  uint8_t blue_{255};
  uint8_t white_{0};
  bool rgbw_{false};
  bool on_{false};
  bool confirmed_valid_{false};
  bool pending_apply_{false};
};

}  // namespace esphome::lighthub
#endif
