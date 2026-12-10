/* TinyKernel - SiFive uart driver */
#include <dev/uart/sifive.h>
#include <lib/io.h>
#include <tk/reg.h>
#include <platform.h>

#define UART_TXDATA 0x00
#define UART_RXDATA 0x04
#define UART_TXCTRL 0x08
#define UART_RXCTRL 0x0c
#define UART_IE     0x10
#define UART_IP     0x14
#define UART_DIV    0x18

#define TXDATA_FULL  (1u << 31)
#define RXDATA_EMPTY (1u << 31)
#define IE_RXWM      (1u << 1)

static uintptr_t uart_base;

void sifive_uart_putc(char c) {
    while (REG32(uart_base + UART_TXDATA) & TXDATA_FULL)
        ;
    REG32(uart_base + UART_TXDATA) = (unsigned char)c;
}

int sifive_uart_getc(char *c) {
    /* reading rxdata pops the fifo, so read it exactly once */
    uint32_t v = REG32(uart_base + UART_RXDATA);
    if (v & RXDATA_EMPTY)
        return -1;
    *c = (char)(v & 0xff);
    return 0;
}

static void sifive_uart_irq(void *arg) {
    char c;
    while (sifive_uart_getc(&c) == 0)
        console_rx_push(c);
}

void sifive_uart_init_early(uintptr_t base, uint32_t clock, uint32_t baud) {
    uart_base = base;
    REG32(base + UART_IE) = 0;
    if (clock && baud)
        REG32(base + UART_DIV) = clock / baud - 1;
    REG32(base + UART_TXCTRL) = 1; /* tx enable, 1 stop bit */
    REG32(base + UART_RXCTRL) = 1; /* rx enable, watermark 0: irq when not empty */
}

void sifive_uart_init(unsigned int irq) {
    register_int_handler(irq, sifive_uart_irq, NULL);
    REG32(uart_base + UART_IE) = IE_RXWM;
    unmask_interrupt(irq);
}
