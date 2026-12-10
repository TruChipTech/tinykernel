/* TinyKernel - m68k definitions */
#pragma once

#define M68K_SR_S        0x2000      /* supervisor */
#define M68K_SR_IPL_MASK 0x0700      /* interrupt priority level */

#define M68K_BOOT_STACK_SIZE 4096

/* exception vector numbers */
#define M68K_VEC_ACCESS_FAULT 2
#define M68K_VEC_AUTOVEC_BASE 24     /* level n interrupt = vector 24 + n */
#define M68K_VEC_AUTOVEC_LAST 31

#ifndef __ASSEMBLY__
#include <tk/compiler.h>
#include <tk/types.h>

/*
 * What m68k_trap_entry leaves on the stack: the registers it pushed followed
 * by the cpu's own exception frame.  The frame format (top 4 bits of
 * fmtvec) decides how much more follows 'fmtvec'.
 */
struct m68k_iframe {
    uint32_t d[8];
    uint32_t a[7];
    uint16_t sr;
    uint32_t pc;
    uint16_t fmtvec;
    uint8_t extra[];
} __PACKED;

void m68k_trap(struct m68k_iframe *frame);
void m68k_context_switch(vaddr_t *old_sp, vaddr_t new_sp);

/* provided by the platform: dispatch the pending interrupts of one priority level (1..7) */
void platform_irq(unsigned int level);
#endif
