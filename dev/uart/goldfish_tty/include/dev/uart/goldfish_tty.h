/* TinyKernel - Goldfish tty (QEMU virtual serial port) */
#pragma once
#include <tk/types.h>

void goldfish_tty_init_early(uintptr_t base);   /* polled output only */
void goldfish_tty_init(unsigned int irq);       /* interrupt driven input */
void goldfish_tty_putc(char c);
int goldfish_tty_getc(char *c);                 /* polled, -1 if nothing */
