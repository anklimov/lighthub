# Routing tests v1.1 (NOT RUN)
| ID | Input | Expected |
|---|---|---|
| RT01 | CAN command to RF target | one selected peer |
| RT02 | RF authorized command to CAN | one CAN TX |
| RT03 | route miss | drop + counter |
| RT04 | same ingress/confirmed CAN echo | no reflection |
| RT05 | two identical TOGGLE commands | two independent deliveries; no fingerprint drop |
| RT06 | radio hop=0 | may consume locally, no forward |
| RT07 | broadcast control default | no cross-transport forwarding |
| RT08 | saturated queue | bounded rejection/counter |
| RT09 | local action | same resolver, no self-forward |
| RT10 | malformed envelope | reject |
| RT11 | unknown peer or unauthorized target | reject |
| RT12 | reconnect | stale until verified report/query |
| RT13 | CAN status from device 3 | local + configured RF subscribers, not route to source |
| RT14 | RF status for another ID | reject |
| RT15 | lookupMAC request from unassigned radio peer with configured logical MAC | forward to configured CAN owner path |
| RT16 | lookup response with MAC and CRC | only matching peer; bytes unchanged |
| RT17 | config request with client ID, seq=ffff | owner path rather than route to client |
| RT18 | unrelated/stale config response or two owners | reject/counter |
| RT19 | RF to RF command | default reject in v1 proposal |
| RT20 | repeated config fragments and interleaving | preserve legitimate stream/retry semantics |
| RT21 | admin/raw pin/OTA no opt-in | cross-transport deny |
| RT22 | multiple CAN status subscriptions | at most one CAN TX |
| RT23 | PI retry/reconnect uncertainty | no app replay or false execution ACK |
