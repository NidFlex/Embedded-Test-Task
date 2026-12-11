# Embedded Test Task: BMS Monitoring Node

Решение тестового задания для позиции Embedded-разработчика. Основной контекст: OCPP 2.0.1 и automotive-применения.

## Структура проекта

* `docs/solution.md`: полное теоретическое решение
* `src/`: исходный код на C
  * `can_init.c` / `can_init.h`: инициализация CAN
  * `bms_task.c` / `bms_task.h`: задача BMS с парсингом и антидребезгом
* `scripts/can_parser.py`: Python-скрипт для парсинга CAN-лога
* `logs/sample_can_log.txt`: пример лога из задания

## Как запустить

    python scripts/can_parser.py logs/sample_can_log.txt

## Важное примечание по интеграции

Перед запуском задачи `BMS_Task` необходимо вызвать функцию инициализации очереди:

    BMS_Task_Init();

Также убедитесь, что макросы `LED_ALARM_GPIO` и `LED_ALARM_PIN` определены в вашем проекте или оставьте значения по умолчанию в `bms_task.c`.

## Целевая платформа

* STM32 (bxCAN / FDCAN)
* FreeRTOS
* ARM Cortex-M4