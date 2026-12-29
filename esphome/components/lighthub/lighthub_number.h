#pragma once

#include "esphome/core/defines.h"
#ifdef USE_NUMBER
#include "esphome/components/number/number.h"
#include "esphome/core/log.h"
#include "lighthub_entity.h"

namespace esphome::lighthub {

class LighthubNumber final : public number::Number, public LighthubItemListener {
 public:
  void set_value_type(NumericType type) { this->value_type_ = type; }
  void set_send_suffix(uint8_t suffix) { this->send_suffix_ = suffix; }

 protected:
  void control(float value) override {
    if (!this->can_write_()) {
      return;
    }
    uint8_t arg_type = 0;
    uint32_t parameter = 0;
    if (!encode_numeric_value(this->value_type_, value, arg_type, parameter)) {
      ESP_LOGW(LH_TAG, "'%s': value %f cannot be encoded", LOG_STR_ARG(this->get_log_name()), value);
      this->parent_->command_failed(this->controller_id_, this->item_id_);
      return;
    }
    if (!this->parent_->send_command(this->controller_id_, this->item_id_, this->subitem_, this->send_suffix_,
                                     COMMAND_VOID, arg_type, parameter)) {
      ESP_LOGW(LH_TAG, "'%s': value was not queued", LOG_STR_ARG(this->get_log_name()));
    }
    // Observed-state only: the next status report publishes the accepted value.
  }

  bool handle_status(const StatusEvent &event) override {
    float value = 0.0f;
    if (!decode_numeric_value(event.arg_type, event.parameter, this->value_type_, value)) {
      return false;
    }
    this->publish_state(value);
    return true;
  }

  void handle_stale() override {
    this->set_has_state(false);
    ESP_LOGW(LH_TAG, "'%s': status is stale", LOG_STR_ARG(this->get_log_name()));
  }

  NumericType value_type_{VALUE_AUTO};
  uint8_t send_suffix_{SUFFIX_SET};
};

}  // namespace esphome::lighthub
#endif
