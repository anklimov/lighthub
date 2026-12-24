#pragma once

#include "esphome/core/defines.h"
#ifdef USE_BINARY_SENSOR
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/core/log.h"
#include "lighthub_entity.h"

namespace esphome::lighthub {

class LighthubBinarySensor final : public binary_sensor::BinarySensor, public LighthubItemListener {
 public:
  void set_value_type(NumericType type) { this->value_type_ = type; }

 protected:
  bool handle_status(const StatusEvent &event) override {
    bool state = false;
    if (command_to_bool(event.command, state)) {
      this->publish_state(state);
      return true;
    }
    float value = 0.0f;
    if (event.command == COMMAND_VOID && this->value_type_ != VALUE_AUTO &&
        decode_numeric_value(event.arg_type, event.parameter, this->value_type_, value)) {
      this->publish_state(value != 0.0f);
      return true;
    }
    return false;
  }

  void handle_stale() override {
    this->invalidate_state();
    ESP_LOGW(LH_TAG, "'%s': status is stale", LOG_STR_ARG(this->get_log_name()));
  }

  NumericType value_type_{VALUE_AUTO};
};

}  // namespace esphome::lighthub
#endif
