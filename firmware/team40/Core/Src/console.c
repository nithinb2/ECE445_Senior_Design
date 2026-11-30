#include "console.h"

#include <stdio.h>

#include "main.h"

extern UART_HandleTypeDef huart2;

#define TX_SIZE 2048
#define RX_SIZE 128

static volatile char tx[TX_SIZE];
static volatile uint16_t tx_head, tx_tail;
static volatile char rx[RX_SIZE];
static volatile uint8_t rx_head, rx_tail;
static bool irq_mode;
static char line_buf[64];
static size_t line_len;

void console_init(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    __HAL_UART_ENABLE_IT(&huart2, UART_IT_RXNE);
    HAL_NVIC_SetPriority(USART2_IRQn, 6, 0);
    HAL_NVIC_EnableIRQ(USART2_IRQn);
    irq_mode = true;
}

int __io_putchar(int ch)
{
    if (!irq_mode) {
        uint8_t c = (uint8_t)ch;
        HAL_UART_Transmit(&huart2, &c, 1, 10);
        return ch;
    }
    uint16_t next = (uint16_t)((tx_head + 1) % TX_SIZE);
    if (next == tx_tail) {
        if (__get_PRIMASK()) return ch;   /* full and can't drain from here: drop */
        while (next == tx_tail) {}
    }
    tx[tx_head] = (char)ch;
    tx_head = next;
    __HAL_UART_ENABLE_IT(&huart2, UART_IT_TXE);
    return ch;
}

void console_flush(void)
{
    while (irq_mode && tx_tail != tx_head) {}
    while (!__HAL_UART_GET_FLAG(&huart2, UART_FLAG_TC)) {}
}

bool console_getline(char *out, size_t n)
{
    while (rx_tail != rx_head) {
        char c = rx[rx_tail];
        rx_tail = (uint8_t)((rx_tail + 1) % RX_SIZE);
        if (c == '\r' || c == '\n') {
            if (line_len == 0) continue;
            size_t k = line_len < n - 1 ? line_len : n - 1;
            for (size_t i = 0; i < k; i++) out[i] = line_buf[i];
            out[k] = '\0';
            line_len = 0;
            printf("\r\n");
            return true;
        }
        if ((c == '\b' || c == 0x7F) && line_len) {
            line_len--;
            printf("\b \b");
        } else if (c >= ' ' && line_len < sizeof(line_buf)) {
            line_buf[line_len++] = c;
            putchar(c);    /* echo */
        }
    }
    return false;
}

void USART2_IRQHandler(void)
{
    uint32_t sr = USART2->SR;
    if (sr & (USART_SR_RXNE | USART_SR_ORE)) {
        char c = (char)USART2->DR;       /* reading DR also clears an overrun */
        uint8_t next = (uint8_t)((rx_head + 1) % RX_SIZE);
        if (next != rx_tail) {
            rx[rx_head] = c;
            rx_head = next;
        }
    }
    if ((sr & USART_SR_TXE) && (USART2->CR1 & USART_CR1_TXEIE)) {
        if (tx_tail != tx_head) {
            USART2->DR = (uint8_t)tx[tx_tail];
            tx_tail = (uint16_t)((tx_tail + 1) % TX_SIZE);
        } else {
            USART2->CR1 &= ~USART_CR1_TXEIE;
        }
    }
}
