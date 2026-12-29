#pragma once
#include <cstdint>
#include <functional>
#include <vector>

namespace esphome::canbus {
constexpr uint8_t CAN_MAX_DATA_LENGTH = 8;
enum Error { ERROR_OK, ERROR_FAIL };
struct CanStatus {
  bool bus_off{false};
};
struct CanFrame {
  uint32_t can_id;
  bool use_extended_id;
  bool remote_transmission_request;
  uint8_t can_data_length_code;
  uint8_t data[CAN_MAX_DATA_LENGTH];
};
class Canbus {
 public:
  std::function<void(const CanFrame &)> receive;
  std::vector<CanFrame> sent;
  Error result{ERROR_OK};
  CanStatus status{};
  CanStatus get_status() const { return status; }
  void add_frame_callback(std::function<void(const CanFrame &)> cb) { receive = cb; }
  Error send_data(const CanFrame &frame) {
    if (result == ERROR_OK)
      sent.push_back(frame);
    return result;
  }
};
}  // namespace esphome::canbus
