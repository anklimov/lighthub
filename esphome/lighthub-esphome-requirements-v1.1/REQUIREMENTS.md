# Requirements
| ID | Требование | Проверка |
|---|---|---|
| FR01 | Три режима | build matrix |
| FR02 | Legacy CAN без изменений | golden vectors, vanilla |
| FR03 | Explicit codec | unit tests |
| FR04 | Registry и explicit routing | RT01–04 |
| FR05 | Dedup, ingress exclusion, hop guard | RT04–06 |
| FR06 | Bounded queues, diagnostics | RT08 |
| FR07 | Native entities/actions/triggers/conditions | automation tests |
| FR08 | Offline и refresh | RT12 |
| FR09 | Packet Interface security | interoperability |
| NFR01 | No blocking callbacks, owned buffers | review/stress |
| NFR02 | No native struct serialization | review/vectors |
| NFR03 | Pinned dependencies | reproducible build |
| NFR04 | No JSON/engine/old slave changes | diff/regression |


| FR10 | Typed routing, discovery MAC/CRC correlation and config owner | RT13–18 |
| FR11 | Preserve subjId and RTR DLC/data_len separately | codec and captures |
| FR12 | Reject unauthorized classes and target, distinguish logical/radio MAC | security matrix |
| FR13 | Nonblocking relay and bounded stream progress | stream stress |
| FR14 | Distinguish item freshness, session and observed execution | automation tests |
| NFR05 | Preserve repeated identical legitimate commands | RT05 |
| NFR06 | PI exact peer compatibility and licensing feasibility | contract gate |
| NFR07 | No unverified admin/OTA exposure; explicit opt-in | policy tests |
