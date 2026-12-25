# Interoperability
A ↔ vanilla: lookupMAC, command/status, multi-node, config, RTR, capture comparison. A ↔ test peer: Packet Interface layer compatibility, envelope, peer identity, loss/retry, security/replay/session/reboot. A ↔ B: same radio checks plus actual LightHub command/status/config/stream and CAN regression. Invalid version/length/flags rejected. Record firmware hashes, ESPHome commit, hardware, captures, expected/actual and result. MAC send success alone is not PASS.


v1.1: add PI reference pair before B, compare actual pinned layer wire fixtures, replay/boot-counter/reset, authorization, config progress under loss, same-channel operation and HA freshness. No independent radio stack claim without reference peer tests.
