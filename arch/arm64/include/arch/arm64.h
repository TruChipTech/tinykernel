/* TinyKernel - arm64 private definitions */
#pragma once

#include <tk/types.h>

/* saved on the stack on every exception; layout is known to exceptions.S */
struct arm64_iframe {
    uint64_t r[31];   /* x0 - x30 */
    uint64_t elr;
    uint64_t spsr;
    uint64_t pad;
};

/* provided by the interrupt controller driver */
void platform_irq(struct arm64_iframe *frame);

void arm64_irq(struct arm64_iframe *frame);
void arm64_sync_exception(struct arm64_iframe *frame);
void arm64_invalid_exception(struct arm64_iframe *frame, unsigned int which);
void arm64_context_switch(vaddr_t *old_sp, vaddr_t new_sp);
void arm64_secondary_entry(uint64_t cpu);
void arm64_secondary_start(void); /* asm entry for secondary cpus */
