/* Exercise the project's F1 HAL with RAM-backed USART registers.
 * Link with stm32f1xx_hal_uart.c, STM32F103xB and the firmware include paths.
 * The harness supplies RXNE and IDLE separately, as after a byte followed
 * by a long gap. RAM does not implement the peripheral's read-to-clear.
 */
#include "stm32f1xx_hal.h"

static USART_TypeDef regs;
static UART_HandleTypeDef uart;
static uint8_t byte;
static unsigned received;

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *h)
{
    received++;
    HAL_UART_Receive_IT(h, &byte, 1);
}

int run_tests(void)
{
    uart.Instance = &regs;
    uart.Init.WordLength = UART_WORDLENGTH_8B;
    uart.Init.Parity = UART_PARITY_NONE;
    uart.RxState = HAL_UART_STATE_READY;
    if (HAL_UART_Receive_IT(&uart, &byte, 1) != HAL_OK) return 1;

    for (unsigned i = 0; i < 2; ++i) {
        if (regs.CR1 & USART_CR1_IDLEIE) return 2;
        if (!(regs.CR1 & USART_CR1_RXNEIE)) return 3;
        regs.DR = '1' + i;
        regs.SR = USART_SR_RXNE;
        HAL_UART_IRQHandler(&uart);
        if (received != i + 1 || byte != '1' + i) return 4;
        regs.SR = USART_SR_IDLE;
        if (regs.CR1 & USART_CR1_IDLEIE) return 5;
    }
    if (uart.RxXferCount != 1 || uart.RxState != HAL_UART_STATE_BUSY_RX) return 6;

    /* Fingerprint framing explicitly enables IDLE independently of RXNE. */
    __HAL_UART_ENABLE_IT(&uart, UART_IT_IDLE);
    if (HAL_UART_AbortReceive(&uart) != HAL_OK) return 7;
    if (HAL_UART_Receive_IT(&uart, &byte, 1) != HAL_OK) return 8;
    if (!(regs.CR1 & USART_CR1_IDLEIE)) return 9;
    return 0;
}
