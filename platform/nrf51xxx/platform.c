/* TinyKernel - Nordic nRF51 platform */
#include <platform.h>
#include <dev/uart/nrf51_uart.h>
#include <tk/reg.h>

#define GPIO_BASE   0x50000000
#define GPIO_OUTSET REG32(GPIO_BASE + 0x508)
#define GPIO_DIRSET REG32(GPIO_BASE + 0x518)

#define UART0_BASE  0x40002000
#define UART0_IRQ   2

void nrf51_timer_init(void);

void platform_early_init(void) {
    /* tx pin idles high */
    GPIO_OUTSET = 1u << NRF51_UART_TX_PIN;
    GPIO_DIRSET = 1u << NRF51_UART_TX_PIN;
    nrf51_uart_init_early(UART0_BASE, NRF51_UART_TX_PIN, NRF51_UART_RX_PIN);
    nrf51_timer_init();
}

void platform_init(void) {
    nrf51_uart_init(UART0_IRQ);
}

void platform_dputc(char c) {
    nrf51_uart_putc(c);
}

int platform_dgetc(char *c) {
    return nrf51_uart_getc(c);
}
