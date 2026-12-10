/* TinyKernel - RISC-V Supervisor Binary Interface calls */
#include <arch/riscv.h>

#if RISCV_S_MODE

#define SBI_EXT_TIME 0x54494D45
#define SBI_EXT_IPI  0x735049
#define SBI_EXT_HSM  0x48534D
#define SBI_EXT_SRST 0x53525354

struct sbiret sbi_call(unsigned long ext, unsigned long fid, unsigned long arg0, unsigned long arg1,
                       unsigned long arg2) {
    register unsigned long a0 __asm__("a0") = arg0;
    register unsigned long a1 __asm__("a1") = arg1;
    register unsigned long a2 __asm__("a2") = arg2;
    register unsigned long a6 __asm__("a6") = fid;
    register unsigned long a7 __asm__("a7") = ext;
    __asm__ volatile("ecall" : "+r"(a0), "+r"(a1) : "r"(a2), "r"(a6), "r"(a7) : "memory");
    return (struct sbiret){ (long)a0, (long)a1 };
}

void sbi_set_timer(uint64_t stime_value) {
#if __riscv_xlen == 64
    sbi_call(SBI_EXT_TIME, 0, stime_value, 0, 0);
#else
    sbi_call(SBI_EXT_TIME, 0, (uint32_t)stime_value, (uint32_t)(stime_value >> 32), 0);
#endif
}

long sbi_send_ipi(unsigned long hart_mask, unsigned long hart_mask_base) {
    return sbi_call(SBI_EXT_IPI, 0, hart_mask, hart_mask_base, 0).error;
}

long sbi_hart_start(unsigned long hartid, unsigned long start_addr, unsigned long opaque) {
    return sbi_call(SBI_EXT_HSM, 0, hartid, start_addr, opaque).error;
}

void sbi_system_reset(uint32_t type, uint32_t reason) {
    sbi_call(SBI_EXT_SRST, 0, type, reason, 0);
}

#endif
