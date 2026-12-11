#ifndef CAN_INIT_H
#define CAN_INIT_H

#include "stm32f4xx_hal.h"

/* Приоритет CAN RX. ОБЯЗАТЕЛЬНО численно >= configMAX_SYSCALL_INTERRUPT_PRIORITY,
   иначе любой xQueueSendFromISR уронит систему. При 4 битах приоритета и
   configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY = 5 допустимы значения 5..15. */
#ifndef BMS_CAN_IRQ_PRIO
#define BMS_CAN_IRQ_PRIO 5
#endif

extern CAN_HandleTypeDef hcan1;
extern CAN_HandleTypeDef hcan2;

void CAN1_Init(void);
void CAN2_Init(void);

#endif