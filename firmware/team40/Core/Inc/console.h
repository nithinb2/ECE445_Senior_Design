#ifndef CONSOLE_H
#define CONSOLE_H

#include <stdbool.h>
#include <stddef.h>

/* USART2 (J203, 115200 8N1) with interrupt-driven buffers so printing never stalls the audio.
   printf goes here through __io_putchar. Leave the USART2 global interrupt off in CubeMX:
   this file provides USART2_IRQHandler. */
void console_init(void);
bool console_getline(char *line, size_t n);   /* true when a full line was typed */
void console_flush(void);                     /* wait until everything is sent */

#endif
