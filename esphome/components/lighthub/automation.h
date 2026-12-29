#pragma once

#include "esphome/core/automation.h"
#include "esphome/core/log.h"
#include "lighthub.h"
#include "lighthub_entity.h"

namespace esphome::lighthub {

template<typename... Ts> class SendCommandAction final : public Action<Ts...> {
 public:
  TEMPLATABLE_VALUE(uint32_t, controller_id)
  TEMPLATABLE_VALUE(uint32_t, item_id)
  TEMPLATABLE_VALUE(uint32_t, subitem)
  TEMPLATABLE_VALUE(uint32_t, suffix)
  TEMPLATABLE_VALUE(uint32_t, command)
  TEMPLATABLE_VALUE(uint32_t, arg_type)
  TEMPLATABLE_VALUE(uint32_t, parameter)
  void set_extensions(uint8_t effect, uint8_t param) {
    this->effect_ = effect;
    this->param_ = param;
  }

  void set_parent(LighthubComponent *parent) { this->parent_ = parent; }

  void play(const Ts &...x) override {
    if (this->parent_ == nullptr) {
      return;
    }
    this->parent_->send_command(this->controller_id_.value(x...), this->item_id_.value(x...),
                                this->subitem_.value(x...), this->suffix_.value(x...), this->command_.value(x...),
                                this->arg_type_.value(x...), this->parameter_.value(x...), this->effect_, this->param_);
  }

 protected:
  uint8_t effect_{0}, param_{0};
  LighthubComponent *parent_{nullptr};
};

template<typename... Ts> class RequestStatusAction final : public Action<Ts...> {
 public:
  TEMPLATABLE_VALUE(uint32_t, controller_id)
  TEMPLATABLE_VALUE(uint32_t, item_id)
  TEMPLATABLE_VALUE(uint32_t, subitem)
  TEMPLATABLE_VALUE(uint32_t, suffix)

  void set_parent(LighthubComponent *parent) { this->parent_ = parent; }

  void play(const Ts &...x) override {
    if (this->parent_ == nullptr) {
      return;
    }
    this->parent_->send_item_query(this->controller_id_.value(x...), this->item_id_.value(x...),
                                   this->subitem_.value(x...), this->suffix_.value(x...));
  }

 protected:
  LighthubComponent *parent_{nullptr};
};

template<typename... Ts> class SetValueAction final : public Action<Ts...> {
 public:
  TEMPLATABLE_VALUE(uint32_t, controller_id)
  TEMPLATABLE_VALUE(uint32_t, item_id)
  TEMPLATABLE_VALUE(uint32_t, subitem)
  TEMPLATABLE_VALUE(uint32_t, suffix)
  TEMPLATABLE_VALUE(float, value)

  void set_parent(LighthubComponent *parent) { this->parent_ = parent; }
  void set_value_type(NumericType type) { this->value_type_ = type; }

  void play(const Ts &...x) override {
    if (this->parent_ == nullptr) {
      return;
    }
    uint8_t arg_type = 0;
    uint32_t parameter = 0;
    const float value = this->value_.value(x...);
    if (!encode_numeric_value(this->value_type_, value, arg_type, parameter)) {
      ESP_LOGW(LH_TAG, "lighthub.set_value: %f cannot be encoded", value);
      this->parent_->command_failed(this->controller_id_.value(x...), this->item_id_.value(x...));
      return;
    }
    this->parent_->send_command(this->controller_id_.value(x...), this->item_id_.value(x...),
                                this->subitem_.value(x...), this->suffix_.value(x...), COMMAND_VOID, arg_type, parameter);
  }

 protected:
  LighthubComponent *parent_{nullptr};
  NumericType value_type_{VALUE_FLOAT};
};

template<typename... Ts> class RequestCapabilitiesAction final : public Action<Ts...> {
 public:
  TEMPLATABLE_VALUE(uint32_t, controller_id)

  void set_parent(LighthubComponent *parent) { this->parent_ = parent; }

  void play(const Ts &...x) override {
    if (this->parent_ == nullptr) {
      return;
    }
    this->parent_->request_capabilities(this->controller_id_.value(x...));
  }

 protected:
  LighthubComponent *parent_{nullptr};
};

}  // namespace esphome::lighthub
