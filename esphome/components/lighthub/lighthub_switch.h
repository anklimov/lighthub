#pragma once

#include "esphome/core/defines.h"
#ifdef USE_SWITCH
#include "esphome/components/switch/switch.h"
#include "esphome/core/log.h"
#include "lighthub_entity.h"

namespace esphome::lighthub {

class LighthubSwitch final : public switch_::Switch, public LighthubItemListener {
 public:
  void set_send_suffix(uint8_t suffix) { this->send_suffix_ = suffix; }

 protected:
  void write_state(bool state) override {
    if (this->parent_ == nullptr) {
      return;
    }
    const uint8_t command = state ? COMMAND_ON : COMMAND_OFF;
    if (!this->parent_->send_command(this->controller_id_, this->item_id_, this->subitem_, this->send_suffix_, command,
                                     STORAGE_VOID, 0)) {
      ESP_LOGW(LH_TAG, "'%s': command was not queued", LOG_STR_ARG(this->get_log_name()));
    }
    // Observed-state only: no optimistic publish. A status report changes the state.
  }

  bool handle_status(const StatusEvent &event) override {
    bool state = false;
    if (command_to_bool(event.command, state)) {
      this->publish_state(state);
      return true;
    }
    return false;
  }

  void handle_stale() override {
    // Switch has no unavailable representation on the native API; clear validity without
    // publishing a fabricated OFF state.
    this->set_has_state(false);
    this->publish_dedup_.next_unknown();
    ESP_LOGW(LH_TAG, "'%s': status is stale", LOG_STR_ARG(this->get_log_name()));
  }

  uint8_t send_suffix_{SUFFIX_CMD};
};

}  // namespace esphome::lighthub
#endif
