#include "bms_task.h"
#include "can_init.h"

// Определение пинов светодиода, если они не заданы в другом месте
#ifndef LED_ALARM_GPIO
#define LED_ALARM_GPIO GPIOC
#endif

#ifndef LED_ALARM_PIN
#define LED_ALARM_PIN GPIO_PIN_13
#endif

QueueHandle_t xCanQueue;

static uint16_t cell_voltage[4] = {0};
static uint8_t  overvoltage_cnt[4] = {0};
static uint8_t  undervoltage_cnt[4] = {0};
static bool     alarm_active = false;

static void parse_cell_voltage(const CanMsg_t *msg);
static void check_thresholds(void);
static void send_alarm_message(void);

// Функция инициализации, которую нужно вызвать перед запуском задач
void BMS_Task_Init(void) {
    xCanQueue = xQueueCreate(10, sizeof(CanMsg_t));
}

void BMS_Task(void *pvParameters) {
    CanMsg_t msg;
    
    for (;;) {
        if (xQueueReceive(xCanQueue, &msg, portMAX_DELAY) == pdTRUE) {
            parse_cell_voltage(&msg);
            check_thresholds();
        }
    }
}

void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan) {
    CAN_RxHeaderTypeDef rxHeader;
    CanMsg_t msg;
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    
    if (hcan->Instance == CAN1) {
        HAL_CAN_GetRxMessage(hcan, CAN_RX_FIFO0, &rxHeader, msg.data);
        msg.id = rxHeader.StdId;
        msg.dlc = rxHeader.DLC;
        
        xQueueSendFromISR(xCanQueue, &msg, &xHigherPriorityTaskWoken);
        portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
    }
}

static void parse_cell_voltage(const CanMsg_t *msg) {
    if (msg->id == 0x1A0 && msg->dlc >= 4) {
        cell_voltage[0] = (msg->data[0] << 8) | msg->data[1];
        cell_voltage[1] = (msg->data[2] << 8) | msg->data[3];
    }
    else if (msg->id == 0x1A1 && msg->dlc >= 4) {
        cell_voltage[2] = (msg->data[0] << 8) | msg->data[1];
        cell_voltage[3] = (msg->data[2] << 8) | msg->data[3];
    }
}

static void check_thresholds(void) {
    bool any_alarm = false;
    
    for (int i = 0; i < 4; i++) {
        uint16_t v = cell_voltage[i];
        
        if (v < CELL_MIN_MV || v > CELL_MAX_MV) {
            if (v < CELL_MIN_MV && ++undervoltage_cnt[i] >= DEBOUNCE_CNT) {
                any_alarm = true;
            }
            if (v > CELL_MAX_MV && ++overvoltage_cnt[i] >= DEBOUNCE_CNT) {
                any_alarm = true;
            }
        } else {
            overvoltage_cnt[i] = 0;
            undervoltage_cnt[i] = 0;
        }
    }
    
    if (any_alarm && !alarm_active) {
        alarm_active = true;
        HAL_GPIO_WritePin(LED_ALARM_GPIO, LED_ALARM_PIN, GPIO_PIN_SET);
        send_alarm_message();
    }
    else if (!any_alarm && alarm_active) {
        alarm_active = false;
        HAL_GPIO_WritePin(LED_ALARM_GPIO, LED_ALARM_PIN, GPIO_PIN_RESET);
    }
}

static void send_alarm_message(void) {
    CanMsg_t alarm = {
        .id = 0x7F0,
        .dlc = 8,
        .data = {0}
    };
    
    for (int i = 0; i < 4; i++) {
        if (overvoltage_cnt[i] >= DEBOUNCE_CNT || undervoltage_cnt[i] >= DEBOUNCE_CNT) {
            alarm.data[0] |= (1 << i);
        }
    }
    alarm.data[1] = (cell_voltage[0] >> 8) & 0xFF;
    alarm.data[2] = cell_voltage[0] & 0xFF;
    
    CAN_TxHeaderTypeDef txHeader = {
        .StdId = alarm.id,
        .IDE = CAN_ID_STD,
        .RTR = CAN_RTR_DATA,
        .DLC = alarm.dlc
    };
    uint32_t txMailbox;
    HAL_CAN_AddTxMessage(&hcan2, &txHeader, alarm.data, &txMailbox);
}