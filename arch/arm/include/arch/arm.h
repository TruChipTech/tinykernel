/* TinyKernel - ARMv7-A private definitions */
#pragma once

#include <tk/types.h>

/* pushed by the fault entry code; layout is known to exceptions.S */
struct arm_fault_frame {
    uint32_t r[13];   /* r0 - r12 */
    uint32_t lr;      /* lr of the interrupted (svc) context */
    uint32_t pc;
    uint32_t spsr;
};

/* pushed by the irq entry code */
struct arm_iframe {
    uint32_t r0, r1, r2, r3, r4, r12, lr;
    uint32_t pc;
    uint32_t spsr;
};

#define ARM_FAULT_UNDEFINED 0
#define ARM_FAULT_SVC       1
#define ARM_FAULT_PREFETCH  2
#define ARM_FAULT_DATA      3
#define ARM_FAULT_FIQ       4

/* provided by the interrupt controller driver */
void platform_irq(void *frame);

void arm_irq(struct arm_iframe *frame);
void arm_fault(struct arm_fault_frame *frame, unsigned int which);
void arm_context_switch(vaddr_t *old_sp, vaddr_t new_sp);
void arm_secondary_entry(uint32_t cpu);
void arm_secondary_start(void); /* asm entry for secondary cpus, r0 = cpu number */
