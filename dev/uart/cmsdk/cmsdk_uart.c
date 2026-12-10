/* TinyKernel - ARM CMSDK APB uart driver */
#include <dev/uart/cmsdk_uart.h>
#include <lib/io.h>
#include <tk/reg.h>
#include <platform.h>

#define UART_DATA      0x00
#define UART_STATE     0x04
#define UART_CTRL      0x08
#define UART_INTSTATUS 0x0c /* write 1 to clear */
#define UART_BAUDDIV   0x10

#define STATE_TXFULL   (1 << 0)
#define STATE_RXFULL   (1 << 1)
#define CTRL_TXEN      (1 << 0)
#define CTRL_RXEN      (1 << 1)
#define CTRL_RXIRQEN   (1 << 3)
#define INT_RX         (1 << 1)

static uintptr_t uart_base;

void cmsdk_uart_putc(char c) {
    while (REG32(uart_base + UART_STATE) & STATE_TXFULL)
        ;
    REG32(uart_base + UART_DATA) = (unsigned char)c;
}

int cmsdk_uart_getc(char *c) {
    if (!(REG32(uart_base + UART_STATE) & STATE_RXFULL))
        return -1;
    *c = (char)REG32(uart_base + UART_DATA);
    return 0;
}

static void cmsdk_uart_irq(void *arg) {
    char c;
    REG32(uart_base + UART_INTSTATUS) = INT_RX;
    while (cmsdk_uart_getc(&c) == 0)
        console_rx_push(c);
}

void cmsdk_uart_init_early(uintptr_t base, uint32_t pclk_hz, uint32_t baud) {
    uart_base = base;
    REG32(base + UART_CTRL) = 0;
    REG32(base + UART_BAUDDIV) = pclk_hz / baud; /* must be >= 16 */
    REG32(base + UART_CTRL) = CTRL_TXEN | CTRL_RXEN;
}

void cmsdk_uart_init(unsigned int rx_irq) {
    register_int_handler(rx_irq, cmsdk_uart_irq, NULL);
    REG32(uart_base + UART_CTRL) |= CTRL_RXIRQEN;
    unmask_interrupt(rx_irq);
}
