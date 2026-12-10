/* TinyKernel - Cortex-M NVIC: the platform interrupt interface */
#include <arch/arm_m.h>
#include <kernel/spinlock.h>
#include <tk/debug.h>
#include <tk/err.h>
#include <platform.h>

static struct {
    int_handler handler;
    void *arg;
} handlers[ARM_M_NUM_IRQS];

void register_int_handler(unsigned int vector, int_handler handler, void *arg) {
    if (vector >= ARM_M_NUM_IRQS)
        panic("register_int_handler: vector %u out of range (ARM_M_NUM_IRQS = %u)\n", vector,
              (unsigned)ARM_M_NUM_IRQS);
    spin_lock_saved_state_t state = arch_interrupt_save();
    handlers[vector].arg = arg;
    handlers[vector].handler = handler;
    arch_interrupt_restore(state);
}

status_t mask_interrupt(unsigned int vector) {
    if (vector >= ARM_M_NUM_IRQS)
        return ERR_INVALID_ARGS;
    NVIC_ICER(vector / 32) = 1u << (vector % 32);
    return NO_ERROR;
}

status_t unmask_interrupt(unsigned int vector) {
    if (vector >= ARM_M_NUM_IRQS)
        return ERR_INVALID_ARGS;
    NVIC_ISER(vector / 32) = 1u << (vector % 32);
    return NO_ERROR;
}

void arm_m_nvic_dispatch(unsigned int irq) {
    if (irq < ARM_M_NUM_IRQS && handlers[irq].handler) {
        handlers[irq].handler(handlers[irq].arg);
    } else {
        /* nobody is listening: silence it instead of storming */
        NVIC_ICER(irq / 32) = 1u << (irq % 32);
        dprintf(INFO, "spurious interrupt %u masked\n", irq);
    }
}
