#pragma once

#include <algorithm>

namespace esphome::light {
struct LightColorValues {
  bool on{false};
  float brightness{1}, color_brightness{1}, red{1}, green{1}, blue{1};
  bool is_on() const { return on; }
  float get_brightness() const { return brightness; }
  float get_color_brightness() const { return color_brightness; }
  float get_red() const { return red; }
  float get_green() const { return green; }
  float get_blue() const { return blue; }
  float white{0};
  float get_white() const { return white; }
};

class LightState {
 public:
  LightColorValues remote_values;
  struct Call {
    LightState &parent;
    LightColorValues target;
    void set_state(bool on) { target.on = on; }
    void set_transition_length(unsigned) {}
    void set_brightness(float value) { target.brightness = value; }
    void set_white(float value) { target.white = value; }
    void set_color_brightness(float value) { target.color_brightness = value; }
    void set_rgb(float r, float g, float b) {
      // ESPHome normalizes color, independently of the brightness field.
      const float peak = std::max({r, g, b});
      target.red = peak ? r / peak : 1;
      target.green = peak ? g / peak : 1;
      target.blue = peak ? b / peak : 1;
    }
    void perform() { parent.remote_values = target; }
  };
  Call make_call() { return {*this, remote_values}; }
};
}  // namespace esphome::light
