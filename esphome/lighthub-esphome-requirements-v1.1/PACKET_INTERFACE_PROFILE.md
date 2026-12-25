# Packet Interface profile — PROPOSED / feasibility gate
Target ESPHome 2026.12.2; resolve exact tag/commit and all upstream dependencies in Stage 0/1. Direct unicast per peer (`peer_address`), no addressing layer with this option. One espnow component, multiple packet interfaces. Use same Wi-Fi channel, stable station MAC selection, explicit peer list, max radio payload 250 until tested. No compression/fragmentation initially; one envelope per PI message. Enable XXTEA + rolling code, HDLC reliability and session, unique keys. Layer order dictated by upstream. See official docs in SOURCES.md. Record actual key derivation, encryption padding, replay state, session and HDLC state machine, byte layout, timeouts/queue constraints, reconnect behavior from pinned source; do not reproduce cryptography from prose.

Agent A consumes actual PI API using external component integration (schema/codegen and C++ callbacks). Agent B feasibility spike: evaluate reuse/port of upstream PI components under applicable licenses and target toolchain; isolate required dependencies (scheduler, preferences, random, clock, ESP-NOW). Alternative compatible implementation only after bit-exact reference vectors and explicit decision. Do not assume ESPHome can be linked unchanged into Arduino/PlatformIO firmware. Pin source license and attribution. If cross-stack feasibility fails, stop and raise architecture decision; raw ESP-NOW is not an implicit fallback.

Evidence: successful ESPHome↔ESPHome reference peer first; then differential test with minimal LightHub-compatible host/target peer, including known keys (test only), boot counters, retransmission, session reset, wrong key, malformed input, loss and restarts. Explicitly record whether PI accepts ownership or copies buffer, return semantics, and callbacks. No assumption that enqueue or MAC ACK is application execution. No new custom security/reliability layer.

## Proposed YAML for upstream layers only (validate against pinned release)
```yaml
espnow:
  auto_add_peer: false
packet_interface:
  - platform: espnow
    id: peer12_pi
    peer_address: 'AA:BB:CC:DD:EE:FF'
    encryption:
      key: !secret lighthub_peer_12_key
      rolling_code_enable: true
    reliability:
      type: hdlc
    session:
```
This is not a full device configuration. Confirm `reliability` and `session` schema, Wi-Fi channel configuration and packet size through actual config validation. LightHub component consumes `peer12_pi`, not a separate raw ESP-NOW receiver.
