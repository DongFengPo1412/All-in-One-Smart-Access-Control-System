/* Capture the command sent by the original AS608 driver. No device I/O. */
#include "usart.h"
#include <string.h>

static uint8_t frame[45];
static unsigned sent;
UART_HandleTypeDef huart1;
uint8_t aRxBuffer[RXBUFFERSIZE_UART1];
volatile uint16_t RX_len;

static void capture(uint8_t data)
{
    if (sent < sizeof frame) frame[sent] = data;
    ++sent;
}

#define HAL_UART_Transmit(port, data, size, timeout) capture(*(data))
static uint32_t ticks;
#define HAL_GetTick() ticks
#define HAL_Delay(ms) (ticks += (ms) + 1u)
#define __get_PRIMASK() 0
#define __disable_irq() ((void)0)
#define __enable_irq() ((void)0)
#include "../STM32_Project/Core/Src/AS608.c"

int run_tests(void)
{
    uint8_t payload[32];
    for (uint8_t page = 0; page < 16; ++page) {
        for (unsigned i = 0; i < sizeof payload; ++i) payload[i] = page * 19 + i * 57;
        sent = 0;
        GZ_WriteNotepad(page, payload);
        if (sent != sizeof frame || frame[9] != 0x18 || frame[10] != page) return 1;
        uint16_t checksum = 0;
        for (unsigned i = 6; i < 43; ++i) checksum += frame[i];
        if (checksum != (frame[43] << 8 | frame[44])) return 2;
    }
    return 0;
}
