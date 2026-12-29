# Typed Routing v1.1 — PROPOSED

**Ограничение 1.2.** Для первого радиопрофиля строки `configFrame` ниже
отложены; по радио запрещены также `get`, bootloader, OTA, admin и broadcast.
`itemQuery` и запрос `capabilities` направляются по цели, ответ `capabilities`
и метрики — по проверенному источнику и разрешённым подпискам. Разрешение
lookup не открывает доступ к конфигурации. Границы [ADR-010](ADR/ADR-010-distributed-automation.md)
имеют приоритет над вариантами расширения таблицы.

One gateway; one CAN segment, direct radio endpoints. No RF-to-RF forwarding or second bridge in v1. CAN is a shared medium, not a per-node physical egress. Logical device IDs globally unique except 0 used for broadcast. Registry separates configured peer MAC, LightHub logical MAC, logical device ID, owner, capabilities and status subscriptions. Reject duplicate/conflicting IDs or MACs; never learn trust from a packet. Route entries are explicit; no flooding fallback.

| Class | Lookup | CAN ingress | Radio ingress |
|---|---|---|---|
| item command, nonzero devID | destination route | selected RF peer or local; CAN target already on bus | authorized CAN destination or local; no other RF |
| item command, devID=0 | broadcast policy | default no cross-transport forwarding | default deny; opt-in CAN broadcast impacts all matching legacy nodes |
| item status | source + subscriptions | deliver local subscribers; selected RF subscribers | validate source belongs to peer; local + CAN if explicitly subscribed |
| lookupMAC request | logical MAC + config owner | selected radio owner only if explicitly configured | authorized unprovisioned peer → configured CAN owner path; no broadcast flood |
| lookupMAC response | pending request MAC | matching radio requester; verify assigned ID and CRC forwarded untouched | matching CAN request only from configured owner |
| configFrame request | client ID + owner + sequence | selected radio owner if configured | configured CAN owner; validate client identity |
| configFrame response | pending client/owner/sequence | corresponding RF client only | authorized CAN client only; no unrelated recipient |
| other types | audited type policy | no cross-transport by default | deny by default until explicit policy |

Local actions use the same authorization/destination resolver but are not treated as received traffic. Only one transmit on CAN for any fanout. Distinguish local delivery and forwarding. For requests/correlation keep bounded pending transactions keyed by class/client/MAC/sequence as applicable; timeout and conflict counters. Never rewrite ID or payload to route. CAN side has no sender authentication: verify identities where inferable, document trust boundary. For mixed ownership require single config owner and avoid competing lookup replies. No automatic CAN master impersonation.

## Duplicate and loop handling
Reliability layer suppresses its own retries; validate its actual guarantees. Do NOT hash (CAN ID,payload) and suppress equal messages: repeated TOGGLE, repeated sensor events and identical config fragments may be legitimate. Only use driver-confirmed TX echo metadata, or PI stable message identity if exposed and proven stable for same delivery. If no stable identity exists, do not claim application dedup across reconnect/reboot. Single gateway, no same-ingress forwarding, one CAN TX, radio hop guard prevent topology loops. Distinguish protocol retransmission (e.g. config request retry) from loop. No application ACK/retry added for commands; after uncertain delivery do not replay non-idempotent operations automatically.

## Runtime
Bounded per-peer queues; fair scheduling; explicit admission and max age; preserve per-stream order; reject queue overflow without hidden success. Status coalescing only for explicitly idempotent state updates, never command/events/config. Reserve control/stream capacity based on measurement; no unbounded retry. Record counters for per-class RX/TX, local delivery, forwarding, policy drops, identity mismatch, missing route, echo, duplicate, TTL, queue, timeout, malformed, correlation mismatch, reset and bus-off.
