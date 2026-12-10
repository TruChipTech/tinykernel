/* TinyKernel - x86 definitions shared by arch/x86 and x86 platforms */
#pragma once

#define X86_CODE_SELECTOR 0x08
#define X86_DATA_SELECTOR 0x10
#define X86_TSS_SELECTOR  0x18

#define X86_CR0_WP  0x00010000
#define X86_CR0_PG  0x80000000
#define X86_CR4_PSE 0x00000010
#define X86_CR4_PAE 0x00000020
#define X86_MSR_EFER 0xC0000080
#define X86_EFER_LME 0x00000100

#define X86_INT_PLATFORM_BASE 32   /* vectors 0-31 are cpu exceptions */

#ifndef __ASSEMBLY__
#include <tk/types.h>

/* register frame saved by the exception stubs (layout known to exceptions.S) */
#if ARCH_X86_64
struct x86_iframe {
    uint64_t di, si, bp, bx, dx, cx, ax;
    uint64_t r8, r9, r10, r11, r12, r13, r14, r15;
    uint64_t vector, err_code;
    uint64_t ip, cs, flags, sp, ss;   /* pushed by the cpu */
};
#else
struct x86_iframe {
    uint32_t di, si, bp, sp_unused, bx, dx, cx, ax;
    uint32_t vector, err_code;
    uint32_t ip, cs, flags;           /* pushed by the cpu (same privilege: no sp/ss) */
};
#endif

/* implemented by the platform: dispatch interrupt (frame->vector >= 32) and EOI */
void platform_irq(struct x86_iframe *frame);

void x86_exception_handler(struct x86_iframe *frame);
void x86_context_switch(vaddr_t *old_sp, vaddr_t new_sp);
void x86_descriptor_init(void);

/* multiboot hand-over, saved by the start code */
extern uint32_t x86_multiboot_magic;
extern uint32_t x86_multiboot_info;

/*
 * Paging.  The start code identity maps the low 4 GiB with large pages.
 * x86_mmu_init() then unmaps page 0 (null pointer guard); the platform
 * calls x86_mmu_set_ram_top() once it knows how much RAM there is, which
 * unmaps everything above it, and x86_mmu_map_device() for MMIO it needs.
 */
void x86_mmu_init(void);
void x86_mmu_set_ram_top(uint64_t top);
void x86_mmu_map_device(uint64_t paddr, uint64_t len);

/* ---- port i/o ---- */
static inline uint8_t inp(uint16_t port) {
    uint8_t v;
    __asm__ volatile("inb %1, %0" : "=a"(v) : "Nd"(port));
    return v;
}
static inline void outp(uint16_t port, uint8_t v) {
    __asm__ volatile("outb %0, %1" : : "a"(v), "Nd"(port));
}
static inline uint16_t inpw(uint16_t port) {
    uint16_t v;
    __asm__ volatile("inw %1, %0" : "=a"(v) : "Nd"(port));
    return v;
}
static inline void outpw(uint16_t port, uint16_t v) {
    __asm__ volatile("outw %0, %1" : : "a"(v), "Nd"(port));
}
static inline void outpd(uint16_t port, uint32_t v) {
    __asm__ volatile("outl %0, %1" : : "a"(v), "Nd"(port));
}

/* ---- cpu ---- */
static inline uint64_t x86_rdtsc(void) {
    uint32_t lo, hi;
    __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | lo;
}
static inline uint64_t x86_rdmsr(uint32_t msr) {
    uint32_t lo, hi;
    __asm__ volatile("rdmsr" : "=a"(lo), "=d"(hi) : "c"(msr));
    return ((uint64_t)hi << 32) | lo;
}
static inline void x86_wrmsr(uint32_t msr, uint64_t v) {
    __asm__ volatile("wrmsr" : : "c"(msr), "a"((uint32_t)v), "d"((uint32_t)(v >> 32)));
}
static inline void x86_cpuid(uint32_t leaf, uint32_t *a, uint32_t *b, uint32_t *c, uint32_t *d) {
    __asm__ volatile("cpuid" : "=a"(*a), "=b"(*b), "=c"(*c), "=d"(*d) : "a"(leaf), "c"(0));
}
static inline unsigned long x86_get_cr2(void) {
    unsigned long v;
    __asm__ volatile("mov %%cr2, %0" : "=r"(v));
    return v;
}
static inline unsigned long x86_get_cr3(void) {
    unsigned long v;
    __asm__ volatile("mov %%cr3, %0" : "=r"(v));
    return v;
}
static inline void x86_set_cr3(unsigned long v) {
    __asm__ volatile("mov %0, %%cr3" : : "r"(v) : "memory");
}

#define X86_CPUID_FEAT_EDX_TSC  (1u << 4)
#define X86_CPUID_FEAT_EDX_APIC (1u << 9)
/* cpuid leaf 1 edx, or 0 if the cpu has no cpuid */
uint32_t x86_cpu_features(void);

#endif
