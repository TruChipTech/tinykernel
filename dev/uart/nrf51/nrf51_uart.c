/* TinyKernel - Nordic nRF51 uart driver */
#include <dev/uart/nrf51_uart.h>
#include <lib/io.h>
#include <tk/reg.h>
#include <platform.h>

#define TASKS_STARTRX  0x000
#define TASKS_STARTTX  0x008
#define EVENTS_RXDRDY  0x108
#define EVENTS_TXDRDY  0x11c
#define EVENTS_ERROR   0x124
#define INTENSET       0x304
#define ERRORSRC       0x480
#define ENABLE         0x500
#define PSELTXD        0x50c
#define PSELRXD        0x514
#define RXD            0x518
#define TXD            0x51c
#define BAUDRATE       0x524
#define CONFIG         0x56c

#define BAUD_115200    0x01d7e000
#define INT_RXDRDY     (1u << 2)

static uintptr_t uart_base;

void nrf51_uart_putc(char c) {
    REG32(uart_base + EVENTS_TXDRDY) = 0;
    REG32(uart_base + TXD) = (unsigned char)c;
    while (!REG32(uart_base + EVENTS_TXDRDY))
        ;
}

int nrf51_uart_getc(char *c) {
    if (!REG32(uart_base + EVENTS_RXDRDY))
        return -1;
    /* clear first: reading RXD raises the event again if more data waits */
    REG32(uart_base + EVENTS_RXDRDY) = 0;
    *c = (char)REG32(uart_base + RXD);
    return 0;
}

static void nrf51_uart_irq(void *arg) {
    char c;
    if (REG32(uart_base + EVENTS_ERROR)) {
        REG32(uart_base + EVENTS_ERROR) = 0;
        REG32(uart_base + ERRORSRC) = 0xf;
    }
    while (nrf51_uart_getc(&c) == 0)
        console_rx_push(c);
}

void nrf51_uart_init_early(uintptr_t base, unsigned int tx_pin, unsigned int rx_pin) {
    uart_base = base;
    REG32(base + ENABLE) = 0;
    REG32(base + PSELTXD) = tx_pin;
    REG32(base + PSELRXD) = rx_pin;
    REG32(base + BAUDRATE) = BAUD_115200;
    REG32(base + CONFIG) = 0; /* no parity, no flow control */
    REG32(base + ENABLE) = 4;
    REG32(base + TASKS_STARTTX) = 1;
    REG32(base + TASKS_STARTRX) = 1;
}

void nrf51_uart_init(unsigned int irq) {
    register_int_handler(irq, nrf51_uart_irq, NULL);
    REG32(uart_base + INTENSET) = INT_RXDRDY;
    unmask_interrupt(irq);
}
