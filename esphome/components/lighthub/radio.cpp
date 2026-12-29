#include "lighthub.h"

#ifdef USE_LIGHTHUB_RADIO
#include <algorithm>
#include <cmath>
#include "esphome/core/log.h"

namespace esphome::lighthub {

namespace {
bool includes(const std::vector<uint8_t> &ids, uint8_t id) {
  return std::find(ids.begin(), ids.end(), id) != ids.end();
}

// Only audited data frames may cross the boundary. Lookup has its own policy.
bool routable(const Frame &f) {
  const auto &id = f.id;
  if (!id.device || f.rtr || f.data_len != f.dlc)
    return false;
  switch (id.type) {
    case itemCommand: {
      ItemCommandPayload p;
      if (!(id.subj >> 6) || !decodeItemCommand(f.data.data(), f.dlc, p) || p.argType >= STORAGE_STRING ||
          p.cmdCode > COMMAND_RESET || (!p.cmdCode && !p.argType))
        return false;
      return p.argType < STORAGE_FLOAT || p.argType > STORAGE_FLOAT_FARENHEIT ||
             std::isfinite(bitsToFloat(p.parameter));
    }
    case itemQuery:
      return !id.status && (id.subj >> 6) && (id.subj & 63) == 63 && f.dlc == 1 && f.data[0] <= SUFFIX_SET;
    case capabilities: {
      Capabilities caps;
      return !id.subj && (id.status ? decodeCapabilities(f.data.data(), f.dlc, caps)
                                    : isValidCapabilitiesRequest(f.data.data(), f.dlc));
    }
    case metric:
      return id.status && (id.subj == UpTime || id.subj == FreeHeap) && f.dlc == 4;
    default:
      return false;
  }
}
}  // namespace

void LighthubComponent::add_radio_peer(packet_interface::PacketInterface *link, uint8_t id, uint64_t mac,
                                       std::vector<uint8_t> targets, std::vector<uint8_t> subscriptions,
                                       bool downlink, bool publish) {
  this->peers_.push_back({link, id, mac, std::move(targets), std::move(subscriptions), downlink, publish});
}

void LighthubComponent::setup_radio_() {
  // All registrations are complete before setup. No vector growth in callbacks.
  for (auto &peer : this->peers_) {
    peer.link = peer.link->top();
    peer.link->add_on_session_state_callback([this, &peer](bool connected) {
      peer.connected = connected;
      peer.reset = true;  // A second "up" can mean that the remote has restarted.
      peer.pending = false;
      peer.count = 0;
      this->counters_.session_resets++;
      ESP_LOGD(LH_TAG, "PI peer %u session %s", peer.id, connected ? "up" : "down");
    });
    peer.link->add_packet_interface_listener([this, &peer](const packet_interface::PacketBuffer &data,
                                                          const packet_interface::PacketMetaData &) {
      uint8_t bytes[MAX_ENVELOPE];
      Frame frame{};
      if (!peer.connected || this->bus_off_ || peer.conflict || this->local_conflict_) {
        this->counters_.policy_dropped++;
        return;
      }
      if (data.size() > sizeof(bytes) || data.copy_to(bytes, data.size()) != data.size() ||
          !decode_envelope(bytes, data.size(), frame)) {
        this->counters_.malformed++;
        return;
      }
      if (frame.rtr) {
        this->counters_.rtr_dropped++;
        return;
      }
      if (peer.count == peer.queue.size()) {
        this->counters_.rx_queue_dropped++;
        return;
      }
      frame.received_ms = millis();
      peer.queue[(peer.head + peer.count) % peer.queue.size()] = frame;
      ++peer.count;
      this->counters_.radio_rx++;
    });
  }
}

LighthubComponent::Peer *LighthubComponent::radio_peer_(uint8_t id) {
  for (auto &peer : this->peers_)
    if (peer.id == id)
      return &peer;
  return nullptr;
}

bool LighthubComponent::session_connected(uint8_t id) const {
  for (const auto &peer : this->peers_)
    if (peer.id == id)
      return peer.connected && !peer.reset && !peer.conflict;
  return false;
}

bool LighthubComponent::available_radio_(uint8_t device) const {
#ifdef LIGHTHUB_RADIO_ONLY
  const auto &peer = this->peers_.front();
  return this->session_connected(peer.id) && includes(peer.targets, device);
#else
  for (const auto &peer : this->peers_)
    if (peer.id == device)
      return peer.downlink && this->session_connected(device);
  return true;  // Ordinary CAN destination.
#endif
}

void LighthubComponent::poll_radio_() {
  for (auto &peer : this->peers_) {
    if (peer.reset) {
#ifdef LIGHTHUB_RADIO_ONLY
      this->invalidate_(0);
      this->confirmed_ = false;
      this->assignment_pending_ = false;
      this->announcing_ = peer.connected;
      for (auto &item : this->locals_)
        item.reported_valid = false;
#else
      this->invalidate_(peer.id);
#endif
      peer.reset = false;
      this->notify_device_(peer.connected ? DeviceEvent::SESSION_UP : DeviceEvent::SESSION_DOWN, peer.id);
    }
    if (peer.pending && millis() - peer.lookup_ms >= 5000) {
      peer.pending = false;
      this->counters_.expired++;
    }
    if (!peer.count)
      continue;
    // One packet per peer per loop, bounded residence time, no TX retry queue.
    const Frame frame = peer.queue[peer.head];
    peer.head = (peer.head + 1) % peer.queue.size();
    --peer.count;
    if (millis() - frame.received_ms > 250)
      this->counters_.expired++;
    else if (!this->local_conflict_ && !peer.conflict && peer.connected)
      this->process_radio_(peer, frame);
  }
}

bool LighthubComponent::send_radio_(Peer &peer, const Frame &frame) {
  uint8_t bytes[MAX_ENVELOPE];
  const size_t size = encode_envelope(frame, bytes);
  if (!size || !this->session_connected(peer.id) || !peer.link->get_send_capacity() ||
      !peer.link->send_to_interface(packet_interface::PacketBuffer(bytes, size), {})) {
    this->counters_.tx_errors++;
    return false;
  }
  this->counters_.radio_tx++;
  return true;
}

bool LighthubComponent::originate_(const Frame &f) {
  const auto &id = f.id;
  if (!id.status && id.type != lookupMAC && !this->route_available(id.device)) {
    this->counters_.policy_dropped++;
    return false;
  }
#ifdef LIGHTHUB_RADIO_ONLY
  auto &peer = this->peers_.front();
  if (id.type != lookupMAC && !routable(f))
    return false;
  const bool sent = this->send_radio_(peer, f);
  if (sent && id.type == lookupMAC) {
    peer.pending = true;
    peer.lookup_ms = millis();
  }
  return sent;
#else
  if (!id.status && id.type != lookupMAC) {
    if (auto *peer = this->radio_peer_(id.device))
      return routable(f) && this->send_radio_(*peer, f);
  }
  bool sent = this->send_can_(f);
  if (id.status && routable(f)) {
    for (auto &peer : this->peers_)
      if (includes(peer.subscriptions, id.device) && this->session_connected(peer.id))
        sent |= this->send_radio_(peer, f);
  }
  return sent;
#endif
}

void LighthubComponent::process_radio_(Peer &peer, const Frame &f) {
  const auto &id = f.id;
  if (id.type == lookupMAC) {
#ifdef LIGHTHUB_RADIO_ONLY
    if (id.status && peer.pending && millis() - peer.lookup_ms < 5000 && f.dlc == 6 &&
        f.mac() == this->local_mac_ && id.device == this->controller_id_) {
      peer.pending = false;
      this->observe_lookup_(f);
      return;
    }
#else
    LookupInfo info;
    if (!id.status && !id.device && !id.subj && peer.mac && f.mac() == peer.mac && f.hop &&
        (f.dlc == 6 || (decodeLookupInfo(f.data.data(), f.dlc, info) && info.mode == LookupMode::App &&
                         info.target == 2 && !info.otaCapable))) {
      if (this->send_can_(f)) {
        peer.pending = true;
        peer.lookup_ms = millis();
        this->counters_.forwarded++;
      }
      return;
    }
#endif
  } else if (routable(f)) {
#ifdef LIGHTHUB_RADIO_ONLY
    if (id.status ? includes(peer.subscriptions, id.device) : peer.downlink && id.device == this->controller_id_) {
      this->process_frame_(f);
      return;
    }
#else
    if (id.status && id.device == peer.id && !this->blocked_(peer.id)) {
      this->process_frame_(f);
      if (peer.publish && f.hop && this->send_can_(f))
        this->counters_.forwarded++;
      return;
    }
    if (!id.status && includes(peer.targets, id.device) && !this->radio_peer_(id.device) &&
        !this->blocked_(id.device)) {
      if (id.device == this->controller_id_) {
        this->process_frame_(f);
        return;
      }
      if (f.hop) {
        if (this->send_can_(f))
          this->counters_.forwarded++;
        return;
      }
    }
#endif
  }
  this->counters_.policy_dropped++;
}

// Return true only for independent local processing. CAN has no sender identity.
bool LighthubComponent::forward_can_(Frame &f) {
  const auto &id = f.id;
  if (this->local_conflict_)
    return false;
  if (id.type == lookupMAC) {
    if (id.status && f.dlc == 6 && id.device) {
      for (auto &peer : this->peers_) {
        if (id.device != peer.id && (!peer.mac || peer.mac != f.mac()))
          continue;
        if (id.device != peer.id || !peer.mac || peer.mac != f.mac()) {
          if (!peer.conflict) {
            peer.conflict = true;
            this->counters_.conflicts++;
            this->invalidate_(peer.id);
            this->notify_device_(DeviceEvent::CONFLICT, peer.id);
          }
        } else if (peer.pending && millis() - peer.lookup_ms < 5000) {
          peer.pending = false;
          f.hop = 0;
          if (this->send_radio_(peer, f))
            this->counters_.forwarded++;
        }
      }
    }
    return true;
  }
  if (id.status && this->radio_peer_(id.device)) {
    this->counters_.policy_dropped++;  // CAN cannot assert ownership of a radio source.
    return false;
  }
  if (!routable(f) || this->blocked_(id.device) || millis() - f.received_ms > 250)
    return id.status || id.device == this->controller_id_;
  f.hop = 0;
  if (id.status) {
    for (auto &peer : this->peers_) {
      if (includes(peer.subscriptions, id.device) && this->session_connected(peer.id) && this->send_radio_(peer, f))
        this->counters_.forwarded++;
    }
    return true;
  }
  if (auto *peer = this->radio_peer_(id.device)) {
    if (!peer->downlink)
      this->counters_.policy_dropped++;
    else if (this->send_radio_(*peer, f))
      this->counters_.forwarded++;
    return false;
  }
  return id.device == this->controller_id_;
}

}  // namespace esphome::lighthub
#endif
