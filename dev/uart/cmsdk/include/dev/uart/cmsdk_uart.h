/* TinyKernel - ARM CMSDK APB uart (MPS2/MPS3 FPGA images) */
#pragma once
#include <tk/types.h>

void cmsdk_uart_init_early(uintptr_t base, uint32_t pclk_hz, uint32_t baud); /* polled output */
void cmsdk_uart_init(unsigned int rx_irq);                                    /* interrupt driven input */
void cmsdk_uart_putc(char c);
int cmsdk_uart_getc(char *c);                                                 /* polled, -1 if nothing */
