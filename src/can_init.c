#include "can_init.h"

CAN_HandleTypeDef hcan1;
CAN_HandleTypeDef hcan2;

void CAN1_Init(void) {
    __HAL_RCC_CAN1_CLK_ENABLE();
    
    hcan1.Instance = CAN1;
    hcan1.Init.Prescaler = 8;
    hcan1.Init.Mode = CAN_MODE_NORMAL;
    hcan1.Init.SyncJumpWidth = 1;
    hcan1.Init.TimeSeg1 = CAN_BS1_13TQ;
    hcan1.Init.TimeSeg2 = CAN_BS2_2TQ;
    
    HAL_CAN_Init(&hcan1);
    
    CAN_FilterTypeDef filter = {0};
    filter.FilterIdHigh = 0x1A0 << 5;
    filter.FilterMaskIdHigh = 0x7FE << 5;
    filter.FilterMode = CAN_FILTERMODE_IDMASK;
    filter.FilterScale = CAN_FILTERSCALE_32BIT;
    filter.FilterFIFOAssignment = CAN_FILTER_FIFO0;
    filter.FilterActivation = ENABLE;
    HAL_CAN_ConfigFilter(&hcan1, &filter);
    
    HAL_CAN_Start(&hcan1);
    HAL_CAN_ActivateNotification(&hcan1, CAN_IT_RX_FIFO0_MSG_PENDING);
}

void CAN2_Init(void) {
    __HAL_RCC_CAN2_CLK_ENABLE();
    
    hcan2.Instance = CAN2;
    hcan2.Init.Prescaler = 8;
    hcan2.Init.Mode = CAN_MODE_NORMAL;
    hcan2.Init.SyncJumpWidth = 1;
    hcan2.Init.TimeSeg1 = CAN_BS1_13TQ;
    hcan2.Init.TimeSeg2 = CAN_BS2_2TQ;
    
    HAL_CAN_Init(&hcan2);
    HAL_CAN_Start(&hcan2);
}