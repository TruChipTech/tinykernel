/* TinyKernel - ARM PL011 uart */
#pragma once
#include <tk/types.h>

void pl011_init_early(uintptr_t base);          /* polled output only */
void pl011_init(unsigned int irq);              /* enable interrupt driven input */
void pl011_putc(char c);
int pl011_getc(char *c);                        /* polled, -1 if nothing */
