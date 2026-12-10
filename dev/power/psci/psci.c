/* TinyKernel - PSCI calls (arm and arm64) */
#include <dev/power/psci.h>

static bool conduit_smc;

void psci_set_conduit_smc(bool use_smc) {
    conduit_smc = use_smc;
}

long psci_call(unsigned long fn, unsigned long a1, unsigned long a2, unsigned long a3) {
#if ARCH_ARM64
    register unsigned long x0 __asm__("x0") = fn;
    register unsigned long x1 __asm__("x1") = a1;
    register unsigned long x2 __asm__("x2") = a2;
    register unsigned long x3 __asm__("x3") = a3;
    if (conduit_smc)
        __asm__ volatile("smc #0" : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3) : : "x4", "x5", "x6", "x7",
                         "x8", "x9", "x10", "x11", "x12", "x13", "x14", "x15", "x16", "x17");
    else
        __asm__ volatile("hvc #0" : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3) : : "x4", "x5", "x6", "x7",
                         "x8", "x9", "x10", "x11", "x12", "x13", "x14", "x15", "x16", "x17");
    return (long)x0;
#else
    register unsigned long r0 __asm__("r0") = fn;
    register unsigned long r1 __asm__("r1") = a1;
    register unsigned long r2 __asm__("r2") = a2;
    register unsigned long r3 __asm__("r3") = a3;
    if (conduit_smc)
        __asm__ volatile(".arch_extension sec\n smc #0" : "+r"(r0), "+r"(r1), "+r"(r2), "+r"(r3));
    else
        __asm__ volatile(".arch_extension virt\n hvc #0" : "+r"(r0), "+r"(r1), "+r"(r2), "+r"(r3));
    return (long)r0;
#endif
}

long psci_cpu_on(unsigned long mpidr, uintptr_t entry, unsigned long context) {
    return psci_call(sizeof(long) == 8 ? PSCI_CPU_ON_64 : PSCI_CPU_ON_32, mpidr, entry, context);
}

void psci_system_off(void) {
    psci_call(PSCI_SYSTEM_OFF, 0, 0, 0);
}

void psci_system_reset(void) {
    psci_call(PSCI_SYSTEM_RESET, 0, 0, 0);
}
