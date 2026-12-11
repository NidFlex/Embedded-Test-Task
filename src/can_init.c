#include "can_init.h"

CAN_HandleTypeDef hcan1;
CAN_HandleTypeDef hcan2;

/* APB1 = 42 MHz (STM32F407 @ 168 MHz).
   42 / 6 / (1 + 11 + 2) = 500.000 kbit/s, sample point = 12/14 = 85.7%.
   Старая конфигурация prescaler 8 + 16 tq давала 328.125 kbit/s. */
#define CAN_PRESC   6u
#define CAN_SEG1    CAN_BS1_11TQ
#define CAN_SEG2    CAN_BS2_2TQ
#define CAN_SJW_SEL CAN_SJW_1TQ   /* именно константа HAL, а не 1 */

#define CAN_SLAVE_START_BANK 14u

static void can_fill_timing(CAN_HandleTypeDef *h)
{
    h->Init.Prescaler            = CAN_PRESC;
    h->Init.Mode                 = CAN_MODE_NORMAL;
    h->Init.SyncJumpWidth        = CAN_SJW_SEL;
    h->Init.TimeSeg1             = CAN_SEG1;
    h->Init.TimeSeg2             = CAN_SEG2;
    h->Init.TimeTriggeredMode    = DISABLE;
    h->Init.AutoBusOff           = ENABLE;
    h->Init.AutoWakeUp           = DISABLE;
    h->Init.AutoRetransmission   = ENABLE;
    h->Init.ReceiveFifoLocked    = DISABLE;
    h->Init.TransmitFifoPriority = DISABLE;
}

void CAN1_Init(void)
{
    hcan1.Instance = CAN1;
    can_fill_timing(&hcan1);
    HAL_CAN_Init(&hcan1);   /* внутри вызовет HAL_CAN_MspInit */

    /* Маска 0x7FE по STID: бит 0 don't care, то есть проходят 0x1A0 и 0x1A1.
       MaskIdLow = 0x0006 требует IDE = 0 и RTR = 0, иначе в FIFO лезут
       extended и remote кадры с теми же младшими битами. */
    CAN_FilterTypeDef f = {0};
    f.FilterIdHigh         = 0x1A0u << 5;
    f.FilterMaskIdHigh     = 0x7FEu << 5;
    f.FilterIdLow          = 0x0000;
    f.FilterMaskIdLow      = 0x0006;
    f.FilterMode           = CAN_FILTERMODE_IDMASK;
    f.FilterScale          = CAN_FILTERSCALE_32BIT;
    f.FilterFIFOAssignment = CAN_FILTER_FIFO0;
    f.FilterBank           = 0;
    f.SlaveStartFilterBank = CAN_SLAVE_START_BANK;
    f.FilterActivation     = ENABLE;
    HAL_CAN_ConfigFilter(&hcan1, &f);

    HAL_CAN_Start(&hcan1);
    HAL_CAN_ActivateNotification(&hcan1, CAN_IT_RX_FIFO0_MSG_PENDING);
}

void CAN2_Init(void)
{
    /* CAN2 это slave-контроллер: фильтры общие, клок CAN1 обязан быть включён. */
    hcan2.Instance = CAN2;
    can_fill_timing(&hcan2);
    HAL_CAN_Init(&hcan2);

    CAN_FilterTypeDef f = {0};
    f.FilterIdHigh         = 0x0000;
    f.FilterMaskIdHigh     = 0x0000;   /* принимаем всё, банк из диапазона CAN2 */
    f.FilterIdLow          = 0x0000;
    f.FilterMaskIdLow      = 0x0000;
    f.FilterMode           = CAN_FILTERMODE_IDMASK;
    f.FilterScale          = CAN_FILTERSCALE_32BIT;
    f.FilterFIFOAssignment = CAN_FILTER_FIFO0;
    f.FilterBank           = CAN_SLAVE_START_BANK;
    f.SlaveStartFilterBank = CAN_SLAVE_START_BANK;
    f.FilterActivation     = DISABLE;
    HAL_CAN_ConfigFilter(&hcan2, &f);

    HAL_CAN_Start(&hcan2);
}

void HAL_CAN_MspInit(CAN_HandleTypeDef *hcan)
{
    GPIO_InitTypeDef g = {0};
    g.Mode  = GPIO_MODE_AF_PP;
    g.Pull  = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_VERY_HIGH;

    if (hcan->Instance == CAN1) {
        __HAL_RCC_CAN1_CLK_ENABLE();
        __HAL_RCC_GPIOA_CLK_ENABLE();
        g.Pin       = GPIO_PIN_11 | GPIO_PIN_12;   /* PA11 RX, PA12 TX */
        g.Alternate = GPIO_AF9_CAN1;
        HAL_GPIO_Init(GPIOA, &g);

        HAL_NVIC_SetPriority(CAN1_RX0_IRQn, BMS_CAN_IRQ_PRIO, 0);
        HAL_NVIC_EnableIRQ(CAN1_RX0_IRQn);
    } else if (hcan->Instance == CAN2) {
        __HAL_RCC_CAN1_CLK_ENABLE();
        __HAL_RCC_CAN2_CLK_ENABLE();
        __HAL_RCC_GPIOB_CLK_ENABLE();
        g.Pin       = GPIO_PIN_12 | GPIO_PIN_13;   /* PB12 RX, PB13 TX */
        g.Alternate = GPIO_AF9_CAN2;
        HAL_GPIO_Init(GPIOB, &g);
    }
}

void CAN1_RX0_IRQHandler(void)
{
    HAL_CAN_IRQHandler(&hcan1);
}