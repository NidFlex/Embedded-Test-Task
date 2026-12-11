# Embedded Test Task: BMS Monitoring Node

Решение тестового задания: узел мониторинга аккумуляторной батареи на STM32,
разбор CAN-лога рулевого блока кнопок, отладка SPI и LIN.

## Структура

* `docs/solution.md`: Часть 1 (volatile, ISR, DMA, C++), Часть 3 (разбор лога), Часть 4 (SPI, LIN)
* `docs/part2_can_dma.md`: Часть 2, архитектура CAN и DMA, расчёты таймингов и фильтра, логика тревоги
* `src/can_init.c` / `.h`: тайминги 500 kbit/s, фильтр 0x1A0 и 0x1A1, MspInit, NVIC
* `src/bms_task.c` / `.h`: задача FreeRTOS, пороги, антидребезг, гистерезис, таймаут свежести
* `src/main_example.c`: порядок инициализации
* `scripts/can_parser.py`: парсер CAN-лога
* `tests/`: pytest на парсер
* `logs/`: пример лога

## Запуск парсера

    python scripts/can_parser.py logs/sample_can_log.txt
    python scripts/can_parser.py logs/sample_can_log.txt --id 0x205

## Тесты

    python -m pytest -q tests

5 тестов: эталонный вывод, устойчивость к комментариям в строке, фильтрация чужих ID,
побитовая маска одновременного нажатия, короткий DLC и неизвестный бит.

## Интеграция

Порядок обязателен, иначе первый кадр уйдёт в несозданную очередь:

    BMS_Task_Init();   /* очередь + GPIO светодиода */
    CAN1_Init();       /* внутри включается прерывание приёма */
    CAN2_Init();
    xTaskCreate(BMS_Task, "bms", 512, NULL, 3, NULL);

Тайминги рассчитаны для APB1 = 42 MHz. При другой частоте пересчитать prescaler.
Приоритет CAN1_RX0_IRQn должен быть численно не меньше configMAX_SYSCALL_INTERRUPT_PRIORITY.

Код рассчитан на существующий проект с STM32CubeF4 и FreeRTOS. Заголовки HAL и FreeRTOS
в репозиторий не входят, поэтому IntelliSense в VS Code показывает ненайденные include.
Это ожидаемо, автономной сборки здесь нет.

## Проверено

* Тайминги: 42 / 6 / 14 = 500.000 kbit/s, sample point 85.7%
* Фильтр: extended и remote кадры отсекаются, 0x1A0 и 0x1A1 проходят
* Логика тревоги прогнана на 6 сценариях, включая 800 циклов устойчивого перенапряжения
* Парсер: 5 тестов

## Целевая платформа

STM32F4 (bxCAN), FreeRTOS, ARM Cortex-M4. Вариант с настоящим DMA для приёма кадров
через внешний контроллер описан в `docs/part2_can_dma.md`.