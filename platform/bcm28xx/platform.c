/* TinyKernel - Raspberry Pi 2/3 platform */
#include <platform.h>
#include <platform/bcm28xx.h>
#include <arch.h>
#include <dev/timer/arm_generic.h>
#include <dev/uart/pl011.h>
#include <kernel/mp.h>
#include <kernel/thread.h>
#include <tk/debug.h>
#include <tk/reg.h>

/* power management block (watchdog) */
#define PM_RSTC         (PM_BASE + 0x1c)
#define PM_RSTS         (PM_BASE + 0x20)
#define PM_WDOG         (PM_BASE + 0x24)
#define PM_PASSWORD     0x5a000000
#define PM_RSTC_FULLRST 0x00000020
#define PM_RSTS_HALT    0x00000555  /* "boot partition 63": the firmware powers off instead */

#if WITH_SMP
void arch_mp_send_ipi(uint32_t cpu_mask, enum mp_ipi ipi) {
    for (uint cpu = 0; cpu < SMP_MAX_CPUS; cpu++) {
        if (cpu_mask & (1u << cpu))
            bcm28xx_send_ipi(cpu, (unsigned int)ipi);
    }
}

void platform_secondary_cpu_init(uint cpu);
void platform_secondary_cpu_init(uint cpu) {
    bcm28xx_intc_init_percpu();
    arm_generic_timer_init_percpu();
}

/* the arch start code parks secondary cores until this becomes non zero */
#if ARCH_ARM64
extern volatile uint32_t arm64_secondary_release;
#define secondary_release arm64_secondary_release
#else
extern volatile uint32_t arm_secondary_release;
#define secondary_release arm_secondary_release
#endif

static void start_secondary_cpus(void) {
    secondary_release = 1;
    __asm__ volatile("dsb sy\n sev");
    for (uint cpu = 1; cpu < SMP_MAX_CPUS; cpu++) {
        for (int i = 0; i < 200 && !mp_is_cpu_online(cpu); i++)
            thread_sleep_ms(1);
    }
}
#endif

void platform_early_init(void) {
    pl011_init_early(UART0_BASE);
    bcm28xx_intc_init();
    arm_generic_timer_init(INT_CNTVIRQ, 0);
}

void platform_init(void) {
    pl011_init(INT_PL011);
#if WITH_SMP
    start_secondary_cpus();
#endif
}

void platform_dputc(char c) {
    pl011_putc(c);
}

int platform_dgetc(char *c) {
    return pl011_getc(c);
}

void platform_halt(platform_halt_action action, platform_halt_reason reason) {
    arch_disable_ints();
    mp_halt_others();
    if (action == HALT_ACTION_SHUTDOWN || action == HALT_ACTION_REBOOT) {
        /* a watchdog reset; with the halt flag set the firmware (and QEMU) power off */
        uint32_t rsts = REG32(PM_RSTS) & ~PM_RSTS_HALT;
        if (action == HALT_ACTION_SHUTDOWN)
            rsts |= PM_RSTS_HALT;
        REG32(PM_RSTS) = PM_PASSWORD | rsts;
        REG32(PM_WDOG) = PM_PASSWORD | 10;
        REG32(PM_RSTC) = PM_PASSWORD | PM_RSTC_FULLRST;
    }
    dprintf(ALWAYS, "system halted\n");
    for (;;)
        arch_idle();
}
