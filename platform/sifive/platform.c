/* TinyKernel - SiFive Freedom E (FE310) and U (FU540) platforms, machine mode */
#include <platform.h>
#include <arch.h>
#include <arch/riscv.h>
#include <dev/interrupt/riscv_plic.h>
#include <dev/uart/sifive.h>
#include <kernel/mp.h>
#include <tk/debug.h>

#define CLINT_BASE 0x02000000
#define PLIC_BASE  0x0c000000

#if SIFIVE_E
/* FE310: one hart, uart0 on plic source 3, mtime runs off the 32.768 kHz rtc clock */
#define UART0_BASE    0x10013000
#define UART0_IRQ     3
#define PLIC_NUM_IRQS 53
#define TIMEBASE_HZ   32768
static unsigned int plic_context(unsigned int hart) {
    return 0;
}
#elif SIFIVE_U
/*
 * FU540: hart 0 is the E51 monitor core (machine mode only, one plic
 * context), harts 1-4 are U54 cores with a machine and a supervisor context
 * each.  The kernel runs in machine mode on whichever harts it is given.
 */
#define UART0_BASE    0x10010000
#define UART0_IRQ     4
#define PLIC_NUM_IRQS 54
#define TIMEBASE_HZ   1000000
static unsigned int plic_context(unsigned int hart) {
    return hart == 0 ? 0 : 2 * hart - 1;
}
#endif

void platform_secondary_cpu_init(uint cpu) {
    riscv_plic_init_percpu(plic_context(riscv_percpu[cpu].hart));
}

void platform_early_init(void) {
    /* keep the baud rate divider set up by the boot rom */
    sifive_uart_init_early(UART0_BASE, 0, 0);
    riscv_plic_init(PLIC_BASE, PLIC_NUM_IRQS);
    riscv_plic_init_percpu(plic_context(riscv_percpu[0].hart));
    riscv_timer_init(CLINT_BASE, TIMEBASE_HZ);
}

void platform_init(void) {
    sifive_uart_init(UART0_IRQ);
    riscv_start_secondary_cpus();
}

void platform_dputc(char c) {
    sifive_uart_putc(c);
}

int platform_dgetc(char *c) {
    return sifive_uart_getc(c);
}

void platform_halt(platform_halt_action action, platform_halt_reason reason) {
    arch_disable_ints();
    mp_halt_others();
    /* these SoCs have no power/reset controller the kernel could use */
    dprintf(ALWAYS, "system halted\n");
    for (;;)
        arch_idle();
}
