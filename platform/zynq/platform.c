/* TinyKernel - Xilinx Zynq-7000 platform (uniprocessor) */
#include <platform.h>
#include <platform/zynq.h>
#include <arch.h>
#include <dev/interrupt/arm_gic.h>
#include <dev/timer/arm_a9_gtimer.h>
#include <dev/uart/cadence.h>
#include <tk/debug.h>
#include <tk/reg.h>

void platform_early_init(void) {
    cadence_uart_init_early(ZYNQ_UART ? UART1_BASE : UART0_BASE);
    arm_gic_init(GICD_BASE, GICC_BASE);
    arm_a9_gtimer_init(GTIMER_BASE, ARM_A9_GTIMER_INT, ZYNQ_GTIMER_HZ);
}

void platform_init(void) {
    cadence_uart_init(ZYNQ_UART ? UART1_INT : UART0_INT);
}

void platform_dputc(char c) {
    cadence_uart_putc(c);
}

int platform_dgetc(char *c) {
    return cadence_uart_getc(c);
}

void platform_halt(platform_halt_action action, platform_halt_reason reason) {
    arch_disable_ints();
    if (action == HALT_ACTION_REBOOT) {
        REG32(SLCR_UNLOCK) = SLCR_UNLOCK_KEY;
        REG32(SLCR_PSS_RST_CTRL) = 1;
    }
    /* the SoC can not power itself off */
    dprintf(ALWAYS, "system halted\n");
    for (;;)
        arch_idle();
}
