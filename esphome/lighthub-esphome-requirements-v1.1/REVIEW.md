# Архитектурное ревью v1.1

| ID | Приоритет | Наблюдение | Решение / gate |
|---|---|---|---|
| R01 | P0 | deviceId в item status — отправитель, не назначение | Typed routing, отдельные подписки статуса |
| R02 | P0 | lookupMAC response в коде содержит MAC (6 байт), subjId=CRC16; документация описывает пустой ответ | MAC correlation, не подменять CRC |
| R03 | P0 | Poll не передаёт RTR в processPacket; поддержка драйверов различается | Сохранять RTR в transport boundary; не обещать status request старым узлам |
| R04 | P0 | ReadConfig/stream используют блокирующее ожидание | Выделить transport progress; не рекурсировать в application Poll |
| R05 | P0 | Wire compatibility Packet Interface на стороне B не доказана | Обязательный feasibility spike, точный pin, межреализационные vectors |
| R06 | P0 | Одинаковые CAN кадры не обязательно дубликаты (TOGGLE, события) | Не дедуплицировать по fingerprint; ограничивать только подтверждённые повторы/echo |
| R07 | P1 | 16-bit subjId используется также для sequence/CRC | Сохранять union semantics, не интерпретировать все типы как item/subitem |
| R08 | P1 | RTR DLC и payload length различны | Модель с DLC и data_length |
| R09 | P1 | Session connected не означает актуальность item | Отдельная freshness, native API proof |
| R10 | P1 | MAC ACK / reliability ACK не подтверждают execution | Не заявлять exactly-once; separate transport and observed-state results |
| R11 | P1 | Радио peer может подделать logical source или отправить системную команду | Per-peer authorization, deny admin by default |
| R12 | P1 | Rolling-code reset после reflash требует восстановления | Reprovisioning/runbook, тест рестарта |
| R13 | P1 | CAN broadcast не содержит TTL/packet identity | Один gateway, split horizon, no RF-to-RF relay v1; hop guard на radio |
| R14 | P1 | Примеры YAML не соответствуют гарантированно schema/API | Помечать как design sketch; CI build matrix |
| R15 | P1 | Старые master могут обслуживать config и одновременно находиться на CAN | Единственный config owner per device; транзакционный маршрут |

Решения PROPOSED, требующие согласования владельца: фиксированный envelope v1 candidate; radio-to-radio forwarding запрещён v1; запрет admin/OTA по умолчанию с отдельным opt-in (не удалять поддержку legacy CAN); ESP32 как первый reference target. Это уточнения, а не утверждение о завершённой реализации. Без снимков шины и pin SHA окончательные golden vectors и protocol freeze невозможны.

Ревью выполнено в текущем диалоге; отдельная независимая модель не запускалась. Исходники прошивок не менялись; сборки и hardware tests не выполнялись.
