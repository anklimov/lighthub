# Architecture
```text
ESPHome entities / automations / HA API
              |
LightHub protocol core — registry — router
              |
       neutral packet API
       /                \
 CAN adapter       ESP-NOW adapter
 ESPHome CAN API   Packet Interface
```
Protocol Core сохраняет command/status/config/stream semantics. Transport не интерпретирует item commands. CAN adapter сохраняет ID/DLC/RTR/payload и legacy scheduling. Radio adapter использует Packet Interface link/layers, не raw espnow и не entity_transport. MAC, Packet Interface peer identity и deviceId — разные пространства имен. Registry хранит явные привязки и last-seen. Callback копирует данные в owned buffer синхронно, затем enqueue; обработка в loop. Bounded queues, без blocking/delay и неограниченных allocations. Отдельные ошибки framing, peer, route, queue, transport, reliability, application timeout. MAC send success не означает delivery или исполнение команды. LightHub firmware реализует совместимую сторону Packet Interface; не предполагать автоматическую совместимость.


## v1.1 boundary details
Neutral frame fields ID/DLC/data_len/RTR; separate ingress metadata from logical fields. Router uses semantic classification; status is source-addressed, not destination-addressed. Registry includes authorization and owner mapping; forward opaque payload unchanged. Radio and CAN interfaces expose admission, transport state and capability, not fictitious command ACKs. Transport progress independent of blocked application stream (STREAM_PROGRESS.md); never recursively call application Poll. Separate per-peer bounded queue and transaction table. No persistent duplicate fingerprint cache for CAN application frames.
