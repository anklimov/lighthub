# Integration contract v1.1 — NOT FROZEN

Stage 0: lock LightHub SHA + board/compiler/build flags and reference CAN captures. Confirm ID and payload encodings, RTR, every relevant packet class, config/OTA sequence and existing status refresh mechanisms. Stage 1: ratify envelope in PROTOCOL.md, typed routing and security policy, queue and deadline budgets, target framework, PI API/wire profile and stream progress. Maintain versioned fixtures shared by both agents; no independent inventions. Stage 2 validates Agent A against ESPHome reference peer and test doubles. Stage 3 validates unmodified LightHub over CAN and completes radio reference vectors; major Agent B implementation only after freeze and Stage 3. A narrow peer feasibility spike before freeze is allowed, but not a production firmware rewrite. Stage 5 end-to-end.

Mandatory freeze checklist:
- [ ] LightHub SHA, ESPHome tag+SHA, framework versions, board definitions and build flags.
- [ ] Legacy raw ID/DLC/RTR/payload captured and cross-checked against source.
- [ ] Envelope version/flags/endian/hop and malformed rejection agreed.
- [ ] PI interoperable peer spike; actual wire vectors incl. security/reliability/session; source licensing.
- [ ] Packet direction/ownership/authorization per class; config correlation and sequence.
- [ ] Queue depth, admission, scheduling, deadlines, error semantics and stream progress.
- [ ] Native entities mapping, status refresh capability and HA availability tested.
- [ ] Owner approval; signed-off version recorded in project.json.

No item currently marked passed. Reference codec fixtures are synthetic, not captured golden vectors. Agent A and B share frozen contract and tests; no incompatible changes without review and migration plan.
