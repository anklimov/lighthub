#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <vector>

namespace esphome::packet_interface {
struct PacketMetaData {};
struct PacketBuffer {
  const uint8_t *data;
  size_t len;
  PacketBuffer(const uint8_t *data, size_t len) : data(data), len(len) {}
  size_t size() const { return len; }
  size_t copy_to(uint8_t *out, size_t cap) const {
    std::memcpy(out, data, std::min(cap, len));
    return std::min(cap, len);
  }
};
struct PacketInterface {
  std::function<void(bool)> session;
  std::function<void(const PacketBuffer &, const PacketMetaData &)> rx;
  std::vector<std::vector<uint8_t>> sent;
  size_t capacity{4};
  PacketInterface *top() { return this; }
  template<typename F> void add_on_session_state_callback(F callback) { session = callback; }
  template<typename F> void add_packet_interface_listener(F callback) { rx = callback; }
  size_t get_send_capacity() const { return capacity; }
  bool send_to_interface(const PacketBuffer &data, const PacketMetaData &) {
    sent.emplace_back(data.data, data.data + data.len);
    return true;
  }
  void receive(std::vector<uint8_t> bytes) { rx({bytes.data(), bytes.size()}, {}); }
};
}  // namespace esphome::packet_interface
