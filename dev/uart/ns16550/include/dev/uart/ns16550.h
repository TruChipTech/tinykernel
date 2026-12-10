/* TinyKernel - NS16550 compatible uart (memory mapped or x86 port i/o) */
#pragma once
#include <tk/types.h>

struct ns16550_config {
    uintptr_t base;       /* MMIO address, or i/o port number when port_io is set */
    uint8_t reg_shift;    /* register spacing: 0 = byte, 2 = 32-bit words */
    bool port_io;         /* x86 only */
    uint32_t clock;       /* input clock in Hz; 0 = leave the baud rate alone */
    uint32_t baud;
};

void ns16550_init_early(const struct ns16550_config *cfg);  /* polled output only */
void ns16550_init(unsigned int irq);                        /* interrupt driven input */
void ns16550_putc(char c);
int ns16550_getc(char *c);                                  /* polled, -1 if nothing */
