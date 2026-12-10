/* TinyKernel - Cadence uart (Xilinx Zynq "uartps") */
#pragma once
#include <tk/types.h>

void cadence_uart_init_early(uintptr_t base);   /* polled output only */
void cadence_uart_init(unsigned int irq);       /* interrupt driven input */
void cadence_uart_putc(char c);
int cadence_uart_getc(char *c);                 /* polled, -1 if nothing */
