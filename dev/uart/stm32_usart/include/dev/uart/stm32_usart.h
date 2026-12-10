/* TinyKernel - STM32 USART (F1/F2/F4 register layout) */
#pragma once
#include <tk/types.h>

void stm32_usart_init_early(uintptr_t base, uint32_t pclk_hz, uint32_t baud); /* polled output */
void stm32_usart_init(unsigned int irq);                                       /* interrupt driven input */
void stm32_usart_putc(char c);
int stm32_usart_getc(char *c);                                                 /* polled, -1 if nothing */
