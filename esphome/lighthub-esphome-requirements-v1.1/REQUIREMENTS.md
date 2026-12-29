# Requirements
| ID | Требование | Проверка |
|---|---|---|
| FR01 | Три режима | build matrix |
| FR02 | Legacy CAN без изменений | golden vectors, vanilla |
| FR03 | Explicit codec | unit tests |
| FR04 | Registry и explicit routing | RT01–04 |
| FR05 | Exclude ingress, guard hops; suppress only verified transport retries/echo, never payload fingerprints | RT04–06 |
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

## Профиль локальной панели · концепция 1.2

| ID | Требование | [Проверка](tests/PANEL_TESTS.md) |
|---|---|---|
| FR15 | Холодный старт и двустороннее управление без сети, HA, Studio и брокера | PT01–02 |
| FR16 | Разделять полученный статус, ожидаемый результат и отсутствие данных; перерисовка не передаёт команды | PT02–04 |
| FR17 | Несколько панелей на шине, адресный опрос с проверкой возможностей, совместимость со старыми узлами | PT03, PT05 |
| FR18 | Исключать команды при конфликте привязки и известном режиме boot/recovery; повторная синхронизация после обслуживания | PT06 |
| NFR08 | Ограничить трафик опроса и задержку интерфейса при перерисовке, загрузке конфигурации и CAN OTA | PT05–07 |
| NFR09 | Сетевые дополнения не блокируют запуск и не вызывают перезагрузок или повтора команд при разрыве | PT08 |
| FR19 | Экспорт Studio с проверкой адресов, стабильными ID и явным выбором Native API / internal / actions | Повторный экспорт, неверный адрес, дубли MQTT |
| FR20 | Одна прикладная привязка и автоматизация для CAN, RF без точки доступа и единственного моста | Матрица трёх сборок и сквозной стенд |
| FR21 | Пассивное обнаружение и раздельная актуальность узла, возможностей и item | Host gateway, PT03, PT06 |
