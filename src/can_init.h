#ifndef CAN_INIT_H
#define CAN_INIT_H

#include "stm32f4xx_hal.h"

extern CAN_HandleTypeDef hcan1;
extern CAN_HandleTypeDef hcan2;

void CAN1_Init(void);
void CAN2_Init(void);

#endif