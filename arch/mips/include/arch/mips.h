/* TinyKernel - MIPS32 definitions */
#pragma once

/* coprocessor 0 registers: number, select */
#define MIPS_C0_BADVADDR 8, 0
#define MIPS_C0_COUNT    9, 0
#define MIPS_C0_COMPARE  11, 0
#define MIPS_C0_STATUS   12, 0
#define MIPS_C0_INTCTL   12, 1
#define MIPS_C0_CAUSE    13, 0
#define MIPS_C0_EPC      14, 0
#define MIPS_C0_PRID     15, 0
#define MIPS_C0_EBASE    15, 1
#define MIPS_C0_CONFIG   16, 0

#define MIPS_STATUS_IE   0x00000001
#define MIPS_STATUS_EXL  0x00000002
#define MIPS_STATUS_ERL  0x00000004
#define MIPS_STATUS_KSU  0x00000018
#define MIPS_STATUS_IM(n) (0x100 << (n))
#define MIPS_STATUS_BEV  0x00400000

#define MIPS_CAUSE_EXCCODE(c) (((c) >> 2) & 0x1f)
#define MIPS_CAUSE_IP(n) (0x100 << (n))
#define MIPS_CAUSE_IP_MASK 0xff00
#define MIPS_CAUSE_IV    0x00800000
#define MIPS_CAUSE_TI    0x40000000
#define MIPS_CAUSE_BD    0x80000000

#define MIPS_IRQ_TIMER 7 /* count/compare, on every core this port supports */

/*
 * Exception frame, in 32-bit words.  The first 4 words are the o32 argument
 * save area of the C handler, the frame proper (struct mips_iframe) follows.
 */
#define MIPS_IFRAME_ARGS     4
#define MIPS_IFRAME_AT       0
#define MIPS_IFRAME_HI       29
#define MIPS_IFRAME_LO       30
#define MIPS_IFRAME_EPC      31
#define MIPS_IFRAME_STATUS   32
#define MIPS_IFRAME_CAUSE    33
#define MIPS_IFRAME_BADVADDR 34
#define MIPS_IFRAME_SLOTS    36

#define MIPS_BOOT_STACK_SIZE 4096

#ifndef __ASSEMBLY__
#include <tk/types.h>

#define _MIPS_C0_READ(reg, sel) ({ \
    uint32_t _v; \
    __asm__ volatile("mfc0 %0, $" #reg ", " #sel : "=r"(_v)); \
    _v; })
#define _MIPS_C0_WRITE(reg, sel, val) \
    do { uint32_t _v = (uint32_t)(val); \
         __asm__ volatile("mtc0 %0, $" #reg ", " #sel "\n\tehb" :: "r"(_v)); } while (0)
#define mips_c0_read(r)       _MIPS_C0_READ(r)
#define mips_c0_write(r, val) _MIPS_C0_WRITE(r, val)

struct mips_iframe {
    uint32_t at, v0, v1, a0, a1, a2, a3;
    uint32_t t0, t1, t2, t3, t4, t5, t6, t7;
    uint32_t s0, s1, s2, s3, s4, s5, s6, s7;
    uint32_t t8, t9, gp, sp, fp, ra;
    uint32_t hi, lo;
    uint32_t epc, status, cause, badvaddr;
    uint32_t pad;
};

void mips_trap(struct mips_iframe *frame);
void mips_context_switch(vaddr_t *old_sp, vaddr_t new_sp);
extern char mips_vectors[];

/* ---- services for platforms ---- */
/* count_hz: rate of the CP0 Count register (usually half the cpu clock) */
void mips_timer_init(uint32_t count_hz);
void mips_timer_irq(void);
uint32_t mips_timer_rate(void);
/* provided by the platform: dispatch the hardware interrupts HW0..HW4;
 * 'pending' has bit n set when cpu interrupt line n (2..6) is active */
void platform_irq(uint32_t pending);
#endif
