#ifndef CAN_INIT_H
#define CAN_INIT_H

#include "stm32f4xx_hal.h"

extern CAN_HandleTypeDef hcan1;
extern CAN_HandleTypeDef hcan2;

void CAN1_Init(void);
void CAN2_Init(void);

#endif
EOF

cat > src/bms_task.h << 'EOF'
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