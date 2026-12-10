/* TinyKernel - Nordic nRF51 uart */
#pragma once
#include <tk/types.h>

void nrf51_uart_init_early(uintptr_t base, unsigned int tx_pin, unsigned int rx_pin); /* 115200 8n1, polled output */
void nrf51_uart_init(unsigned int irq);                                               /* interrupt driven input */
void nrf51_uart_putc(char c);
int nrf51_uart_getc(char *c);                                                         /* polled, -1 if nothing */
