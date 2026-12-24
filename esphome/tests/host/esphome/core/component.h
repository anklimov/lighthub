#pragma once

namespace esphome {
class Component {
 public:
  virtual void setup() = 0;
  virtual void loop() = 0;
  virtual void dump_config() = 0;
  void mark_failed() { failed = true; }
  bool failed{false};
};
}  // namespace esphome
