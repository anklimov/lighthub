# План реализации v1.1
0. Source audit, pin SHA/toolchain, capture actual CAN frames. Confirm documented layout across deployed targets; inspect payload ABI, RTR and stream semantics.
1. Ratify architecture, proposed envelope and typed routing; narrow PI peer feasibility spike permitted for contract design. Freeze preliminary interface after reference evidence; final freeze before major Agent B implementation, after Stage 3.
2. Agent A: external component, CAN, Packet Interface, gateway, entities, test radio peer, build/test matrix.
3. Agent A + vanilla LightHub over CAN, unchanged firmware; radio reference peer validation, contract freeze and owner approval. Do not equate reference peer with LightHub radio interop.
4. Agent B: minimal firmware transport abstraction, compatible PI peer and stream progress; CAN regression.
5. End-to-end acceptance across CAN/radio and automations.

Each stage exit requires evidence (source SHA, fixtures, logs and expected/actual results). Stage 0 and proposed designs can start now; no major Agent B coding before frozen contract and Stage 3. Preserve legacy CAN, JSON, automation engine, old slave firmware. No second application protocol or custom crypto. One gateway, no mesh; v1 RF-to-RF relay excluded as proposal. Admin/OTA cross-radio is explicit policy opt-in, not removal of legacy functionality. See REVIEW.md for design changes requiring owner ratification.
