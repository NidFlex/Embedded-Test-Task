#ifndef BMS_TASK_H
#define BMS_TASK_H

#include "stm32f4xx_hal.h"
#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"

#define CELL_MIN_MV  2500
#define CELL_MAX_MV  4200
#define DEBOUNCE_CNT 3

typedef struct {
    uint32_t id;
    uint8_t  data[8];
    uint8_t  dlc;
} CanMsg_t;

extern QueueHandle_t xCanQueue;

void BMS_Task(void *pvParameters);
void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan);

#endif