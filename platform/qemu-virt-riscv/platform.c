/* TinyKernel - QEMU virt (RISC-V) platform */
#include <platform.h>
#include <arch.h>
#include <arch/riscv.h>
#include <dev/interrupt/riscv_plic.h>
#include <dev/uart/ns16550.h>
#include <kernel/mp.h>
#include <tk/debug.h>
#include <tk/reg.h>

/* hw/riscv/virt.c */
#define TEST_BASE     0x00100000
#define CLINT_BASE    0x02000000
#define PLIC_BASE     0x0c000000
#define UART0_BASE    0x10000000
#define UART0_IRQ     10
#define PLIC_NUM_IRQS 96
#define TIMEBASE_HZ   10000000

#define TEST_PASS  0x5555
#define TEST_FAIL  0x3333
#define TEST_RESET 0x7777

/* each hart has a machine context followed by a supervisor context */
static unsigned int plic_context(unsigned int hart) {
#if RISCV_S_MODE
    return 2 * hart + 1;
#else
    return 2 * hart;
#endif
}

void platform_secondary_cpu_init(uint cpu) {
    riscv_plic_init_percpu(plic_context(riscv_percpu[cpu].hart));
}

void platform_early_init(void) {
    static const struct ns16550_config uart = { .base = UART0_BASE };
    ns16550_init_early(&uart);
    riscv_plic_init(PLIC_BASE, PLIC_NUM_IRQS);
    riscv_plic_init_percpu(plic_context(riscv_percpu[0].hart));
    riscv_timer_init(CLINT_BASE, TIMEBASE_HZ);
}

void platform_init(void) {
    ns16550_init(UART0_IRQ);
    riscv_start_secondary_cpus();
}

void platform_dputc(char c) {
    ns16550_putc(c);
}

int platform_dgetc(char *c) {
    return ns16550_getc(c);
}

void platform_halt(platform_halt_action action, platform_halt_reason reason) {
    bool failed = (reason == HALT_REASON_TEST_FAIL || reason == HALT_REASON_SW_PANIC);

    arch_disable_ints();
    mp_halt_others();
#if RISCV_S_MODE
    if (action == HALT_ACTION_SHUTDOWN)
        sbi_system_reset(SBI_RESET_SHUTDOWN, failed ? 1 : 0);
    else if (action == HALT_ACTION_REBOOT)
        sbi_system_reset(SBI_RESET_COLD_REBOOT, 0);
#else
    /* the "sifive test" device ends the emulation */
    if (action == HALT_ACTION_SHUTDOWN)
        REG32(TEST_BASE) = failed ? (TEST_FAIL | (1 << 16)) : TEST_PASS;
    else if (action == HALT_ACTION_REBOOT)
        REG32(TEST_BASE) = TEST_RESET;
#endif
    dprintf(ALWAYS, "system halted\n");
    for (;;)
        arch_idle();
}
