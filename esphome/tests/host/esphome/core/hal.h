#pragma once
#include <cstdint>

namespace esphome {
inline uint32_t now_ms = 0;
inline uint32_t millis() { return now_ms; }
}  // namespace esphome
