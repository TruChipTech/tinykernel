/* TinyKernel - ARM MPS2/MPS3 platform */
#include <platform.h>
#include <arch/arm_m.h>
#include <dev/uart/cmsdk_uart.h>

void platform_early_init(void) {
    cmsdk_uart_init_early(MPS2_UART0_BASE, MPS2_PCLK_HZ, 115200);
    arm_m_systick_init(MPS2_SYSCLK_HZ);
}

void platform_init(void) {
    cmsdk_uart_init(MPS2_UART0_RX_IRQ);
}

void platform_dputc(char c) {
    cmsdk_uart_putc(c);
}

int platform_dgetc(char *c) {
    return cmsdk_uart_getc(c);
}
