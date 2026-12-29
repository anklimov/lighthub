#pragma once

#include <array>
#include "lighthub_protocol.h"

namespace esphome::lighthub {

// One owned classic extended frame. No driver bitfields or borrowed buffers.
struct Frame {
  lighthub_protocol::CanIdentifier id{};
  uint32_t received_ms{0};
  std::array<uint8_t, 8> data{};
  uint8_t dlc{0};
  uint8_t data_len{0};
  uint8_t hop{1};
  bool rtr{false};

  uint32_t identifier() const {
    uint32_t result = UINT32_MAX;
    lighthub_protocol::encodeCanIdentifier(id.subj, id.device, id.type, id.status, result);
    return result;
  }
  uint64_t mac() const {
    uint64_t result = 0;
    for (unsigned i = 0; i < 6; ++i)
      result = (result << 8) | data[i];
    return result;
  }
};

// Candidate v1 above Packet Interface, aligned with tests/reference_codec.py.
constexpr size_t MAX_ENVELOPE = 18;
inline size_t encode_envelope(const Frame &f, uint8_t *out) {
  const auto id = f.identifier();
  if (id > 0x1FFFFFFF || f.hop > 1 || f.dlc > 8 || f.data_len != (f.rtr ? 0 : f.dlc))
    return 0;
  out[0] = 'L';
  out[1] = 'H';
  out[2] = 1;
  out[3] = f.rtr;
  lighthub_protocol::writeLe32(out + 4, id);
  out[8] = f.dlc;
  out[9] = f.hop;
  memcpy(out + 10, f.data.data(), f.data_len);
  return 10 + f.data_len;
}

inline bool decode_envelope(const uint8_t *in, size_t size, Frame &f) {
  if (size < 10 || size > MAX_ENVELOPE || in[0] != 'L' || in[1] != 'H' || in[2] != 1 ||
      in[3] > 1 || in[8] > 8 || in[9] > 1 || size != 10U + (in[3] ? 0U : in[8]) ||
      !lighthub_protocol::decodeCanIdentifier(lighthub_protocol::readLe32(in + 4), f.id))
    return false;
  f.rtr = in[3];
  f.dlc = in[8];
  f.hop = in[9];
  f.data_len = size - 10;
  memcpy(f.data.data(), in + 10, f.data_len);
  return true;
}

}  // namespace esphome::lighthub
