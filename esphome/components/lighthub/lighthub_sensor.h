#pragma once

#include "esphome/core/defines.h"
#ifdef USE_SENSOR
#include <cmath>

#include "esphome/components/sensor/sensor.h"
#include "esphome/core/log.h"
#include "lighthub_entity.h"

namespace esphome::lighthub {

class LighthubSensor final : public sensor::Sensor, public LighthubItemListener {
 public:
  void set_value_type(NumericType type) { this->value_type_ = type; }

 protected:
  bool handle_status(const StatusEvent &event) override {
    float value = 0.0f;
    if (!decode_numeric_value(event.arg_type, event.parameter, this->value_type_, value)) {
      return false;
    }
    this->publish_state(value);
    return true;
  }

  void handle_stale() override {
    // Sensor reports NaN to the API rather than a fabricated numeric value.
    this->publish_state(NAN);
    ESP_LOGW(LH_TAG, "'%s': status is stale", LOG_STR_ARG(this->get_log_name()));
  }

  NumericType value_type_{VALUE_AUTO};
};

}  // namespace esphome::lighthub
#endif
