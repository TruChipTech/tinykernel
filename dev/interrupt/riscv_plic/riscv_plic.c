/* TinyKernel - RISC-V PLIC driver */
#include <dev/interrupt/riscv_plic.h>
#include <arch.h>
#include <kernel/spinlock.h>
#include <tk/debug.h>
#include <tk/err.h>
#include <tk/reg.h>
#include <platform.h>

#ifndef PLIC_MAX_INT
#define PLIC_MAX_INT 128
#endif

#define PLIC_PRIORITY(irq)        (plic_base + 4 * (irq))
#define PLIC_ENABLE(ctx, irq)     (plic_base + 0x2000 + 0x80 * (ctx) + 4 * ((irq) / 32))
#define PLIC_THRESHOLD(ctx)       (plic_base + 0x200000 + 0x1000 * (ctx))
#define PLIC_CLAIM(ctx)           (plic_base + 0x200004 + 0x1000 * (ctx))

static uintptr_t plic_base;
static unsigned int plic_num_irqs;
static unsigned int cpu_context[SMP_MAX_CPUS];
static spin_lock_t plic_lock = SPIN_LOCK_INITIAL_VALUE;

static struct {
    int_handler handler;
    void *arg;
} handlers[PLIC_MAX_INT];

void riscv_plic_init(uintptr_t base, unsigned int num_irqs) {
    plic_base = base;
    plic_num_irqs = MIN(num_irqs, PLIC_MAX_INT);
    for (unsigned int irq = 1; irq < plic_num_irqs; irq++)
        REG32(PLIC_PRIORITY(irq)) = 0;
}

void riscv_plic_init_percpu(unsigned int context) {
    cpu_context[arch_curr_cpu_num()] = context;
    for (unsigned int irq = 0; irq < plic_num_irqs; irq += 32)
        REG32(PLIC_ENABLE(context, irq)) = 0;
    REG32(PLIC_THRESHOLD(context)) = 0;
}

void register_int_handler(unsigned int vector, int_handler handler, void *arg) {
    if (vector == 0 || vector >= PLIC_MAX_INT)
        panic("register_int_handler: vector %u out of range\n", vector);
    spin_lock_saved_state_t state;
    spin_lock_irqsave(&plic_lock, state);
    handlers[vector].handler = handler;
    handlers[vector].arg = arg;
    spin_unlock_irqrestore(&plic_lock, state);
}

/* external interrupts are routed to the boot cpu */
status_t mask_interrupt(unsigned int vector) {
    if (vector == 0 || vector >= plic_num_irqs)
        return ERR_INVALID_ARGS;
    spin_lock_saved_state_t state;
    spin_lock_irqsave(&plic_lock, state);
    REG32(PLIC_ENABLE(cpu_context[0], vector)) &= ~(1u << (vector % 32));
    spin_unlock_irqrestore(&plic_lock, state);
    return NO_ERROR;
}

status_t unmask_interrupt(unsigned int vector) {
    if (vector == 0 || vector >= plic_num_irqs)
        return ERR_INVALID_ARGS;
    spin_lock_saved_state_t state;
    spin_lock_irqsave(&plic_lock, state);
    REG32(PLIC_PRIORITY(vector)) = 1;
    REG32(PLIC_ENABLE(cpu_context[0], vector)) |= 1u << (vector % 32);
    spin_unlock_irqrestore(&plic_lock, state);
    return NO_ERROR;
}

/* called from the arch trap handler on an external interrupt */
void platform_irq(void *frame);
void platform_irq(void *frame) {
    unsigned int ctx = cpu_context[arch_curr_cpu_num()];
    for (;;) {
        uint32_t irq = REG32(PLIC_CLAIM(ctx));
        if (irq == 0)
            break;
        if (irq < PLIC_MAX_INT && handlers[irq].handler)
            handlers[irq].handler(handlers[irq].arg);
        REG32(PLIC_CLAIM(ctx)) = irq; /* complete */
    }
}
