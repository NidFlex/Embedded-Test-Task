# Embedded Test Task: BMS Monitoring Node

Решение тестового задания для позиции Embedded-разработчика. Основной контекст: OCPP 2.0.1 и automotive-применения.

## Структура проекта

- `docs/solution.md` — полное теоретическое решение (Часть 1, 3, 4 и архитектурные пояснения)
- `src/` — исходный код на C (Часть 2)
  - `can_init.c` / `can_init.h` — инициализация CAN
  - `bms_task.c` / `bms_task.h` — задача BMS с парсингом и антидребезгом
- `scripts/can_parser.py` — Python-скрипт для парсинга CAN-лога
- `logs/sample_can_log.txt` — пример лога из задания

## Как запустить

```bash
python scripts/can_parser.py logs/sample_can_log.txt
```