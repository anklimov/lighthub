#pragma once

#include "esphome/core/defines.h"
#ifdef USE_BUTTON
#include "esphome/components/button/button.h"
#include "esphome/core/log.h"
#include "lighthub.h"

namespace esphome::lighthub {

class LighthubButton final : public button::Button {
 public:
  void set_parent(LighthubComponent *parent) { this->parent_ = parent; }
  void set_controller_id(uint8_t controller_id) { this->controller_id_ = controller_id; }
  void set_item_id(uint16_t item_id) { this->item_id_ = item_id; }
  void set_subitem(uint8_t subitem) { this->subitem_ = subitem; }
  void set_send_suffix(uint8_t suffix) { this->send_suffix_ = suffix; }
  void set_command(uint8_t command) { this->command_ = command; }

 protected:
  void press_action() override {
    if (this->parent_ == nullptr) {
      return;
    }
    if (!this->parent_->send_command(this->controller_id_, this->item_id_, this->subitem_, this->send_suffix_,
                                     this->command_, STORAGE_VOID, 0)) {
      ESP_LOGW(LH_TAG, "'%s': command was not queued", LOG_STR_ARG(this->get_log_name()));
    }
  }

  LighthubComponent *parent_{nullptr};
  uint8_t controller_id_{0};
  uint16_t item_id_{0};
  uint8_t subitem_{63};
  uint8_t send_suffix_{SUFFIX_CMD};
  uint8_t command_{COMMAND_TOGGLE};
};

}  // namespace esphome::lighthub
#endif
