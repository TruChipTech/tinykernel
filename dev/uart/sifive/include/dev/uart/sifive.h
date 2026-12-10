/* TinyKernel - SiFive uart (FE310, FU540, ...) */
#pragma once
#include <tk/types.h>

/* clock 0 = keep the divider programmed by the boot rom */
void sifive_uart_init_early(uintptr_t base, uint32_t clock, uint32_t baud); /* polled output only */
void sifive_uart_init(unsigned int irq);                                     /* interrupt driven input */
void sifive_uart_putc(char c);
int sifive_uart_getc(char *c);                                               /* polled, -1 if nothing */
