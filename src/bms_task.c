#include <stdbool.h>
#include <string.h>

#include "bms_task.h"
#include "can_init.h"

#ifndef LED_ALARM_GPIO
#define LED_ALARM_GPIO GPIOC
#endif
#ifndef LED_ALARM_PIN
#define LED_ALARM_PIN GPIO_PIN_13
#endif
#ifndef LED_ALARM_CLK_ENABLE
#define LED_ALARM_CLK_ENABLE() __HAL_RCC_GPIOC_CLK_ENABLE()
#endif

#define CELL_COUNT        4u
#define CELL_STALE_MS     500u
#define STARTUP_GRACE_MS  1000u
#define ALARM_REPEAT_MS   100u
#define HYST_MV           50u
#define GOOD_TO_CLEAR     3u
#define CNT_SAT           0xFFu

#define FAULT_UNDER  0x01u
#define FAULT_OVER   0x02u
#define FAULT_STALE  0x04u

#define ALARM_ID_STATUS    0x7F0u
#define ALARM_ID_VOLTAGES  0x7F1u

typedef struct {
    uint16_t mv;
    uint32_t last_tick;
    bool     valid;
    uint8_t  bad_cnt;
    uint8_t  good_cnt;
    uint8_t  reason;
    bool     fault;
} cell_t;

QueueHandle_t xCanQueue;
volatile uint32_t g_can_lost_frames;

static cell_t   cell[CELL_COUNT];
static bool     alarm_active;
static uint32_t task_start_tick;
static uint32_t last_alarm_tx;

static void parse_cell_voltage(const CanMsg_t *msg);
static void cell_on_sample(uint8_t i, uint16_t mv, uint32_t now);
static void cells_check_stale(uint32_t now);
static void alarm_output(uint32_t now);
static void send_status_frame(void);
static void send_voltage_frame(void);
static bool tx_frame(uint32_t id, const uint8_t d[8]);

bool BMS_Task_Init(void)
{
    memset(cell, 0, sizeof(cell));
    alarm_active      = false;
    g_can_lost_frames = 0;

    LED_ALARM_CLK_ENABLE();
    GPIO_InitTypeDef g = {0};
    g.Pin   = LED_ALARM_PIN;
    g.Mode  = GPIO_MODE_OUTPUT_PP;
    g.Pull  = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(LED_ALARM_GPIO, &g);
    HAL_GPIO_WritePin(LED_ALARM_GPIO, LED_ALARM_PIN, GPIO_PIN_RESET);

    /* Очередь обязана существовать до CAN1_Init, иначе первый кадр уйдёт в NULL. */
    xCanQueue = xQueueCreate(BMS_CAN_QUEUE_LEN, sizeof(CanMsg_t));
    return (xCanQueue != NULL);
}

void BMS_Task(void *pvParameters)
{
    CanMsg_t msg;
    (void)pvParameters;

    task_start_tick = xTaskGetTickCount();
    last_alarm_tx   = task_start_tick;

    for (;;) {
        /* Таймаут нужен, чтобы обслуживать stale и повтор тревоги при молчании шины. */
        if (xQueueReceive(xCanQueue, &msg, pdMS_TO_TICKS(20)) == pdTRUE) {
            parse_cell_voltage(&msg);
        }
        uint32_t now = xTaskGetTickCount();
        cells_check_stale(now);
        alarm_output(now);
    }
}

void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan)
{
    BaseType_t woken = pdFALSE;

    if (hcan->Instance != CAN1) {
        return;
    }

    /* В FIFO0 три слота. Вычитываем все, иначе при пачке кадров будет overrun.
       Аппаратный overrun виден по биту FOVR0 в CAN_ESR. */
    while (HAL_CAN_GetRxFifoFillLevel(hcan, CAN_RX_FIFO0) > 0u) {
        CAN_RxHeaderTypeDef hdr;
        CanMsg_t msg;

        if (HAL_CAN_GetRxMessage(hcan, CAN_RX_FIFO0, &hdr, msg.data) != HAL_OK) {
            break;
        }
        if (hdr.IDE != CAN_ID_STD) {
            continue;
        }
        msg.id  = hdr.StdId;
        msg.dlc = (uint8_t)hdr.DLC;

        if (xQueueSendFromISR(xCanQueue, &msg, &woken) != pdTRUE) {
            g_can_lost_frames++;
        }
    }

    portYIELD_FROM_ISR(woken);
}

static void parse_cell_voltage(const CanMsg_t *msg)
{
    uint8_t base;

    if (msg->id == 0x1A0u)      base = 0u;
    else if (msg->id == 0x1A1u) base = 2u;
    else                        return;

    if (msg->dlc < 4u) {
        return;
    }

    /* Big-Endian, шаг 1 мВ. Каст до сдвига, чтобы не зависеть от int promotion. */
    uint16_t v0 = (uint16_t)((uint16_t)msg->data[0] << 8) | msg->data[1];
    uint16_t v1 = (uint16_t)((uint16_t)msg->data[2] << 8) | msg->data[3];
    uint32_t now = xTaskGetTickCount();

    cell_on_sample(base,      v0, now);
    cell_on_sample(base + 1u, v1, now);
}

static void cell_on_sample(uint8_t i, uint16_t mv, uint32_t now)
{
    cell_t *c = &cell[i];
    c->mv        = mv;
    c->last_tick = now;
    c->valid     = true;
    c->reason   &= (uint8_t)~FAULT_STALE;

    if (mv < CELL_MIN_MV || mv > CELL_MAX_MV) {
        if (c->bad_cnt < CNT_SAT) c->bad_cnt++;
        c->good_cnt = 0;

        /* ПРАВКА 1: не теряем причину, пока авария уже защёлкнута. */
        uint8_t r = (mv < CELL_MIN_MV) ? FAULT_UNDER : FAULT_OVER;
        if (c->bad_cnt >= DEBOUNCE_CNT) {
            c->fault  = true;
            c->reason = r;
        } else if (c->fault) {
            c->reason |= r;
        }
    } else {
        if (c->good_cnt < CNT_SAT) c->good_cnt++;
        c->bad_cnt = 0;
        /* Гистерезис: снимаем только если значение ушло внутрь диапазона на HYST_MV. */
        if (c->fault && c->good_cnt >= GOOD_TO_CLEAR &&
            mv >= (CELL_MIN_MV + HYST_MV) && mv <= (CELL_MAX_MV - HYST_MV)) {
            c->fault  = false;
            c->reason = 0;
        }
    }
}

static void cells_check_stale(uint32_t now)
{
    for (uint8_t i = 0; i < CELL_COUNT; i++) {
        cell_t *c = &cell[i];
        bool expired = c->valid ? ((now - c->last_tick) > pdMS_TO_TICKS(CELL_STALE_MS))
                                : ((now - task_start_tick) > pdMS_TO_TICKS(STARTUP_GRACE_MS));
        if (expired) {
            c->fault   = true;
            c->reason |= FAULT_STALE;
        } else if (c->reason == 0u && c->bad_cnt == 0u &&
                   c->mv >= CELL_MIN_MV && c->mv <= CELL_MAX_MV) {
            /* ПРАВКА 2: снимаем stale-fault только если значение реально в диапазоне.
               Было bad_cnt < DEBOUNCE_CNT, из-за чего при возврате шины с опасным
               значением авария на пару кадров уходила в "снято". */
            c->fault = false;
        }
    }
}

static void alarm_output(uint32_t now)
{
    bool any = false;
    for (uint8_t i = 0; i < CELL_COUNT; i++) {
        if (cell[i].fault) any = true;
    }

    if (any && !alarm_active) {
        alarm_active = true;
        HAL_GPIO_WritePin(LED_ALARM_GPIO, LED_ALARM_PIN, GPIO_PIN_SET);
        send_status_frame();
        send_voltage_frame();
        last_alarm_tx = now;
    } else if (!any && alarm_active) {
        alarm_active = false;
        HAL_GPIO_WritePin(LED_ALARM_GPIO, LED_ALARM_PIN, GPIO_PIN_RESET);
        send_status_frame();
    } else if (any && (now - last_alarm_tx) >= pdMS_TO_TICKS(ALARM_REPEAT_MS)) {
        /* Повтор, чтобы потеря одного кадра не спрятала аварию. */
        send_status_frame();
        send_voltage_frame();
        last_alarm_tx = now;
    }
}

static void send_status_frame(void)
{
    uint8_t d[8] = {0};
    uint16_t vmin = 0xFFFFu, vmax = 0u;
    bool have_valid = false;

    for (uint8_t i = 0; i < CELL_COUNT; i++) {
        if (cell[i].reason & FAULT_UNDER) d[0] |= (uint8_t)(1u << i);
        if (cell[i].reason & FAULT_OVER)  d[1] |= (uint8_t)(1u << i);
        if (cell[i].reason & FAULT_STALE) d[2] |= (uint8_t)(1u << i);
        if (cell[i].valid) {
            have_valid = true;
            if (cell[i].mv < vmin) vmin = cell[i].mv;
            if (cell[i].mv > vmax) vmax = cell[i].mv;
        }
    }
    if (!have_valid) vmin = 0u;

    d[3] = (uint8_t)(alarm_active ? 0x01u : 0x00u);
    d[4] = (uint8_t)(vmin >> 8);
    d[5] = (uint8_t)(vmin & 0xFFu);
    d[6] = (uint8_t)(vmax >> 8);
    d[7] = (uint8_t)(vmax & 0xFFu);

    (void)tx_frame(ALARM_ID_STATUS, d);
}

static void send_voltage_frame(void)
{
    uint8_t d[8];
    for (uint8_t i = 0; i < CELL_COUNT; i++) {
        d[2u * i]      = (uint8_t)(cell[i].mv >> 8);
        d[2u * i + 1u] = (uint8_t)(cell[i].mv & 0xFFu);
    }
    (void)tx_frame(ALARM_ID_VOLTAGES, d);
}

static bool tx_frame(uint32_t id, const uint8_t d[8])
{
    CAN_TxHeaderTypeDef h = {0};
    uint32_t mailbox;

    h.StdId              = id;
    h.IDE                = CAN_ID_STD;
    h.RTR                = CAN_RTR_DATA;
    h.DLC                = 8u;
    h.TransmitGlobalTime = DISABLE;

    if (HAL_CAN_GetTxMailboxesFreeLevel(&hcan2) == 0u) {
        return false;
    }
    return (HAL_CAN_AddTxMessage(&hcan2, &h, (uint8_t *)d, &mailbox) == HAL_OK);
}