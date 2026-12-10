/* TinyKernel - ARM PL011 uart driver */
#include <dev/uart/pl011.h>
#include <lib/io.h>
#include <tk/reg.h>
#include <platform.h>

#define UART_DR    0x00
#define UART_FR    0x18
#define UART_IBRD  0x24
#define UART_FBRD  0x28
#define UART_LCRH  0x2c
#define UART_CR    0x30
#define UART_IFLS  0x34
#define UART_IMSC  0x38
#define UART_MIS   0x40
#define UART_ICR   0x44

#define FR_RXFE (1 << 4)
#define FR_TXFF (1 << 5)

static uintptr_t uart_base;

void pl011_putc(char c) {
    while (REG32(uart_base + UART_FR) & FR_TXFF)
        ;
    REG32(uart_base + UART_DR) = (unsigned char)c;
}

int pl011_getc(char *c) {
    if (REG32(uart_base + UART_FR) & FR_RXFE)
        return -1;
    *c = (char)(REG32(uart_base + UART_DR) & 0xff);
    return 0;
}

static void pl011_irq(void *arg) {
    char c;
    while (pl011_getc(&c) == 0)
        console_rx_push(c);
    REG32(uart_base + UART_ICR) = 0x7ff;
}

void pl011_init_early(uintptr_t base) {
    uart_base = base;
    REG32(base + UART_CR) = 0;
    REG32(base + UART_IMSC) = 0;
    REG32(base + UART_ICR) = 0x7ff;
    REG32(base + UART_LCRH) = (3 << 5) | (1 << 4);          /* 8n1, fifo */
    REG32(base + UART_CR) = (1 << 0) | (1 << 8) | (1 << 9); /* enable, tx, rx */
}

void pl011_init(unsigned int irq) {
    REG32(uart_base + UART_IFLS) = 0;                       /* irq at 1/8 fifo */
    REG32(uart_base + UART_IMSC) = (1 << 4) | (1 << 6);     /* rx + rx timeout */
    register_int_handler(irq, pl011_irq, NULL);
    unmask_interrupt(irq);
}
