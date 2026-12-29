# Радиоконтракт · техническая фиксация ожидается

Принятие [концепции 1.2](ADR/ADR-010-distributed-automation.md) разрешает разработку
компонента и стендов. Следующий список относится к переходу от прототипа к
радиоклиенту прошивки LightHub ([этапы 3–4](IMPLEMENTATION_BASELINE.md)).
Первый радиопрофиль исключает передачу конфигурации и OTA. На CAN они
остаются обязательной частью регрессионных испытаний.

Mandatory freeze checklist:
- [ ] LightHub SHA, ESPHome tag+SHA, framework versions, board definitions and build flags.
- [ ] Legacy raw ID/DLC/RTR/payload captured and cross-checked against source.
- [ ] Envelope version/flags/endian/hop and malformed rejection agreed.
- [ ] PI interoperable peer spike; actual wire vectors incl. security/reliability/session; source licensing.
- [ ] Packet direction/ownership/authorization per class; config correlation and sequence.
- [ ] Queue depth, admission, scheduling, deadlines, error semantics and stream progress.
- [ ] Native entities mapping, status refresh capability and HA availability tested.
- [ ] Radio wire contract approval; signed-off version recorded in project.json.

No item currently marked passed. Reference codec fixtures are synthetic, not captured golden vectors. Agent A and B share frozen contract and tests; no incompatible changes without review and migration plan.
