/* Use the actual unlock driver and serial framing with simulated time. */
#include "usart.h"
#include "access_events.h"
#include <string.h>

UART_HandleTypeDef huart1;
uint8_t aRxBuffer[RXBUFFERSIZE_UART1];
volatile uint16_t RX_len;
static uint32_t now;
static unsigned sent;
static uint8_t command;
static void capture(uint8_t data)
{
    if (sent++ == 9) command = data;
}

#define HAL_GetTick() now
#define HAL_Delay(ms) (now += (ms))
#define HAL_UART_Transmit(port, data, size, timeout) capture(*(data))
#define __get_PRIMASK() 0
#define __disable_irq() ((void)0)
#define __enable_irq() ((void)0)
#include "../STM32_Project/Core/Src/AS608.c"

static void ack(uint8_t code, int score)
{
    uint8_t len = score < 0 ? 3 : 7;
    uint8_t data[] = {0xef,1,255,255,255,255,7,0,len,code,0,2,0,(uint8_t)score,0,0};
    uint16_t sum = 0;
    for (unsigned i=6; i<7u+len; ++i) sum += data[i];
    data[7+len] = sum >> 8;
    data[8+len] = sum;
    RX_len = len+9;
    memcpy(aRxBuffer, data, RX_len);
    sent = 0;
}

int run_tests(void)
{
    SearchResult result;
    FaceEvent face = {0};
    face_listen(&face, 1);
    /* Loss of the module in each stage, including across clock wrap. */
    for (unsigned stage=0; stage<3; ++stage) {
        now = UINT32_MAX - 1000;
        sent = 0;
        if (GZ_PollUnlock(&result) != FP_PENDING || command != 1) return 1;
        for (unsigned i=0; i<stage; ++i) {
            ack(0, -1);
            if (GZ_PollUnlock(&result) != FP_PENDING || command != (i ? 0x1b : 2)) return 2;
        }
        uint32_t start = now;
        for (unsigned t=1; t<2000; ++t) {
            now = start+t;
            int notified = t == 100 || t == 1000 || t == 1001 || t == 1900;
            if (notified) face_notify(&face,now);
            if (GZ_PollUnlock(&result) != FP_PENDING || now != start+t) return 3;
            if (face_take(&face,now) != notified || face_take(&face,now)) return 4;
        }
        ++now;
        if (GZ_PollUnlock(&result) != FP_TIMEOUT || !GZ_EndUnlock()) return 5;
    }
    /* No finger, ordinary match, truncated success and failed search. */
    if (GZ_PollUnlock(&result) != FP_PENDING) return 6;
    ack(2,-1);
    if (GZ_PollUnlock(&result) != FP_PENDING || sent) return 7;
    for (int success=0; success<2; ++success) {
        if (GZ_PollUnlock(&result) != FP_PENDING) return 8;
        for (unsigned i=0; i<3; ++i) {
            ack(0,-1);
            if (GZ_PollUnlock(&result) != FP_PENDING) return 9;
        }
        if (success) {
            ack(0,101);
            if (GZ_PollUnlock(&result) != FP_RESULT || result.pageID != 2 || result.mathscore != 101) return 10;
        } else {
            ack(9,-1);
            if (GZ_PollUnlock(&result) != FP_REJECTED) return 11;
        }
    }
    if (GZ_PollUnlock(&result) != FP_PENDING) return 12;
    ack(0,-1);
    if (!GZ_EndUnlock() || RX_len) return 13;
    if (GZ_PollUnlock(&result) != FP_PENDING || command != 1) return 14;
    if (GZ_EndUnlock()) return 15;
    return 0;
}
