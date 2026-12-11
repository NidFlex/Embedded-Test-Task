/* Пример интеграции. SystemClock_Config должен дать APB1 = 42 MHz,
   иначе тайминги CAN из can_init.c не дадут 500 kbit/s. */
#include "bms_task.h"
#include "can_init.h"

extern void SystemClock_Config(void);

int main(void)
{
    HAL_Init();
    SystemClock_Config();

    /* Строго до CAN1_Init: внутри CAN1_Init включается прерывание приёма. */
    if (!BMS_Task_Init()) {
        for (;;) { /* нет памяти под очередь */ }
    }

    CAN1_Init();
    CAN2_Init();

    xTaskCreate(BMS_Task, "bms", 512, NULL, 3, NULL);
    vTaskStartScheduler();

    for (;;) { }
}