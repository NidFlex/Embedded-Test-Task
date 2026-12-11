#ifndef BMS_TASK_H
#define BMS_TASK_H

#include <stdbool.h>
#include <stdint.h>

#include "stm32f4xx_hal.h"
#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"

#define CELL_MIN_MV        2500u
#define CELL_MAX_MV        4200u
#define DEBOUNCE_CNT       3u
#define BMS_CAN_QUEUE_LEN  16u

typedef struct {
    uint32_t id;
    uint8_t  data[8];
    uint8_t  dlc;
} CanMsg_t;

extern QueueHandle_t xCanQueue;

/* Пишет только ISR, читает задача. Выровненный 32-битный доступ на Cortex-M4
   атомарен, поэтому критическая секция не нужна. */
extern volatile uint32_t g_can_lost_frames;

bool BMS_Task_Init(void);
void BMS_Task(void *pvParameters);
void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan);

#endif