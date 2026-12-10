/*
 * TinyKernel - Cadence uart driver (Xilinx Zynq-7000)
 *
 * The baud rate generator is left as the boot loader configured it.
 */
#include <dev/uart/cadence.h>
#include <lib/io.h>
#include <tk/reg.h>
#include <platform.h>

#define UART_CR     0x00
#define UART_MR     0x04
#define UART_IER    0x08
#define UART_IDR    0x0c
#define UART_ISR    0x14
#define UART_RXTOUT 0x1c
#define UART_RXWM   0x20
#define UART_SR     0x2c
#define UART_FIFO   0x30

#define CR_RXRST    (1 << 0)
#define CR_TXRST    (1 << 1)
#define CR_RX_EN    (1 << 2)
#define CR_TX_EN    (1 << 4)
#define CR_RSTTO    (1 << 6)
#define SR_RXEMPTY  (1 << 1)
#define SR_TXFULL   (1 << 4)
#define INT_RXTRIG  (1 << 0)
#define INT_TIMEOUT (1 << 8)

static uintptr_t uart_base;

void cadence_uart_putc(char c) {
    while (REG32(uart_base + UART_SR) & SR_TXFULL)
        ;
    REG32(uart_base + UART_FIFO) = (unsigned char)c;
}

int cadence_uart_getc(char *c) {
    if (REG32(uart_base + UART_SR) & SR_RXEMPTY)
        return -1;
    *c = (char)(REG32(uart_base + UART_FIFO) & 0xff);
    return 0;
}

static void cadence_uart_irq(void *arg) {
    char c;
    while (cadence_uart_getc(&c) == 0)
        console_rx_push(c);
    REG32(uart_base + UART_ISR) = 0xffffffff;
    REG32(uart_base + UART_CR) = CR_RX_EN | CR_TX_EN | CR_RSTTO; /* restart the rx timeout */
}

void cadence_uart_init_early(uintptr_t base) {
    uart_base = base;
    REG32(base + UART_IDR) = 0xffffffff;
    REG32(base + UART_MR) = 0x20; /* 8n1, normal mode */
    REG32(base + UART_CR) = CR_RX_EN | CR_TX_EN | CR_RXRST | CR_TXRST;
}

void cadence_uart_init(unsigned int irq) {
    REG32(uart_base + UART_RXWM) = 1;    /* interrupt on every character */
    REG32(uart_base + UART_RXTOUT) = 10;
    REG32(uart_base + UART_ISR) = 0xffffffff;
    REG32(uart_base + UART_IER) = INT_RXTRIG | INT_TIMEOUT;
    register_int_handler(irq, cadence_uart_irq, NULL);
    unmask_interrupt(irq);
}
