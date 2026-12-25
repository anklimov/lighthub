# Evidence and sources — 2026-12-24
Source snapshots viewed on public master; exact SHA not captured, not a reproducible source freeze. Source observations in PROTOCOL and REVIEW must be verified by Stage 0 against deployed firmware.

- https://github.com/anklimov/lighthub/blob/master/lighthub/candriver.h — canid_t layout, subjId, enum values, API.
- https://github.com/anklimov/lighthub/blob/master/lighthub/candriver.cpp — sendStatus(), sendRemoteID(), Poll(), processPacket(), stream/config paths.
- https://github.com/anklimov/lighthub/blob/master/documentation/integrations/can_lightspot.md — CAN 50 kbps, address semantics, datagram description and documented lookup discrepancy.
- https://esphome.io/components/packet_interface/ — layer order, XXTEA, rolling code, reliability, session.
- https://esphome.io/components/packet_interface/espnow/ — unicast peer_address behavior and common channel requirement.
- https://next.esphome.io/blog/2026/12/16/packet-interface/ — layered design, distinction from entity/packet transport.

No hardware captures, compiler tests, exact commit hashes or actual Packet Interface byte vectors provided in this review. A failed raw file URL lookup was resolved by reading the repository's actual candriver filenames. Candidate radio framing is authored design, not existing LightHub or ESPHome protocol. Source documents are linked, not reproduced.
