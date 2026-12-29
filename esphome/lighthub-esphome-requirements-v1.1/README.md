# LightHub ESPHome — концепция 1.2

**Принята владельцем 29.12.2026.** [План этапов](IMPLEMENTATION_BASELINE.md) и
[ADR-010](ADR/ADR-010-distributed-automation.md) определяют объём работ.
Путь каталога оставлен для совместимости ссылок. [Протокол CAN — 1.1](../../protocol/README.md).

1. [Роли и режимы](PRODUCT.md) · [архитектура](ARCHITECTURE.md) · [требования](REQUIREMENTS.md).
2. Этап 1: [компонент `lighthub`](../components/lighthub/README.md), [автоматизации](ESPHOME_AUTOMATIONS.md),
   [панель](LOCAL_PANEL.md), [Waveshare YAML](../lighthub-panel.yaml), [PT01–PT08](tests/PANEL_TESTS.md).
3. [Маршрутизация](ROUTING.md) · [профиль Packet Interface](PACKET_INTERFACE_PROFILE.md) ·
   [условия фиксации радиоконтракта](INTEGRATION_CONTRACT.md). Согласована архитектура;
   формат радиопакета и совместимость прошивок требуют проверки.

`REVIEW.md`, задания `agents/` и нумерация Stage 0–5 в материалах 1.1 — исходное ревью.
`examples/` содержит эскизы. SOURCE означает проверку по [исходникам](SOURCES.md),
PROPOSED — проект технического решения, OPEN — открытый вопрос. Сборка не заменяет стенд.
