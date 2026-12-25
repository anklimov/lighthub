# LightHub ESPHome — Implementation Baseline v1.1-review
2026-12-24. Редакция для запуска Stage 0 и проектирования Agent A; не утверждённый бинарный контракт и не результат стендовых испытаний.

Начать с REVIEW.md, IMPLEMENTATION_BASELINE.md, PROTOCOL.md, ROUTING.md, INTEGRATION_CONTRACT.md, PACKET_INTERFACE_PROFILE.md. Затем задания agents/. Предыдущая редакция сохранена отдельным архивом. Основные решения пользователя сохранены: один прикладной протокол, legacy CAN без изменений, dual gateway, Packet Interface, native ESPHome automations, принятый XXTEA профиль.

Статусы доказательств: SOURCE = проверено по публичному исходнику/документации master, PROPOSED = проектное решение, OPEN = требует подтверждения. До фиксации SHA и испытаний SOURCE не означает совместимость всех сборок. См. SOURCES.md. Примеры YAML компонента LightHub — проекты схемы, не компилируемые конфиги.
