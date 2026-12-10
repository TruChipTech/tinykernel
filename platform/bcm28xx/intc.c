/*
 * TinyKernel - Raspberry Pi 2/3 interrupt controllers
 *
 * Two levels: the BCM2836 "local" controller gives every core its own timer
 * and mailbox interrupts plus one line for all peripherals; behind that line
 * sits the older BCM2835 controller with the peripheral ("GPU") interrupts.
 */
#include <platform/bcm28xx.h>
#include <kernel/mp.h>
#include <kernel/spinlock.h>
#include <tk/debug.h>
#include <tk/err.h>
#include <tk/reg.h>
#include <arch.h>
#include <platform.h>

/* BCM2835 controller */
#define IRQ_BASIC_PENDING   (ARMCTRL_INTC_BASE + 0x00)
#define IRQ_PENDING1        (ARMCTRL_INTC_BASE + 0x04)
#define IRQ_PENDING2        (ARMCTRL_INTC_BASE + 0x08)
#define IRQ_ENABLE1         (ARMCTRL_INTC_BASE + 0x10)
#define IRQ_ENABLE2         (ARMCTRL_INTC_BASE + 0x14)
#define IRQ_ENABLE_BASIC    (ARMCTRL_INTC_BASE + 0x18)
#define IRQ_DISABLE1        (ARMCTRL_INTC_BASE + 0x1c)
#define IRQ_DISABLE2        (ARMCTRL_INTC_BASE + 0x20)
#define IRQ_DISABLE_BASIC   (ARMCTRL_INTC_BASE + 0x24)

/* BCM2836 local controller */
#define LOCAL_GPU_ROUTING       (ARM_LOCAL_BASE + 0x0c)
#define LOCAL_TIMER_INT_CTL(c)  (ARM_LOCAL_BASE + 0x40 + 4 * (c))
#define LOCAL_MBOX_INT_CTL(c)   (ARM_LOCAL_BASE + 0x50 + 4 * (c))
#define LOCAL_IRQ_SOURCE(c)     (ARM_LOCAL_BASE + 0x60 + 4 * (c))
#define LOCAL_MBOX_SET(c, m)    (ARM_LOCAL_BASE + 0x80 + 16 * (c) + 4 * (m))
#define LOCAL_MBOX_CLR(c, m)    (ARM_LOCAL_BASE + 0xc0 + 16 * (c) + 4 * (m))

static struct {
    int_handler handler;
    void *arg;
} handlers[BCM_NUM_INTS];

static spin_lock_t intc_lock = SPIN_LOCK_INITIAL_VALUE;

void bcm28xx_intc_init_percpu(void) {
    uint cpu = arch_curr_cpu_num();
    REG32(LOCAL_TIMER_INT_CTL(cpu)) = 0;
    REG32(LOCAL_MBOX_CLR(cpu, 0)) = 0xffffffff;
    REG32(LOCAL_MBOX_INT_CTL(cpu)) = 1; /* mailbox 0 carries the IPIs */
}

void bcm28xx_intc_init(void) {
    REG32(IRQ_DISABLE1) = 0xffffffff;
    REG32(IRQ_DISABLE2) = 0xffffffff;
    REG32(IRQ_DISABLE_BASIC) = 0xffffffff;
    REG32(LOCAL_GPU_ROUTING) = 0; /* peripheral interrupts go to core 0 as IRQ */
    bcm28xx_intc_init_percpu();
}

void register_int_handler(unsigned int vector, int_handler handler, void *arg) {
    if (vector >= BCM_NUM_INTS)
        panic("register_int_handler: vector %u out of range\n", vector);
    spin_lock_saved_state_t state;
    spin_lock_irqsave(&intc_lock, state);
    handlers[vector].handler = handler;
    handlers[vector].arg = arg;
    spin_unlock_irqrestore(&intc_lock, state);
}

static status_t set_mask(unsigned int vector, bool enable) {
    if (vector < 32) {
        REG32(enable ? IRQ_ENABLE1 : IRQ_DISABLE1) = 1u << vector;
    } else if (vector < 64) {
        REG32(enable ? IRQ_ENABLE2 : IRQ_DISABLE2) = 1u << (vector - 32);
    } else if (vector < 72) {
        REG32(enable ? IRQ_ENABLE_BASIC : IRQ_DISABLE_BASIC) = 1u << (vector - 64);
    } else if (vector >= INT_CNTPSIRQ && vector <= INT_CNTVIRQ) {
        /* the timer interrupts are per core: this acts on the calling cpu */
        spin_lock_saved_state_t state;
        spin_lock_irqsave(&intc_lock, state);
        uint cpu = arch_curr_cpu_num();
        uint32_t bit = 1u << (vector - INT_CNTPSIRQ);
        uint32_t v = REG32(LOCAL_TIMER_INT_CTL(cpu));
        REG32(LOCAL_TIMER_INT_CTL(cpu)) = enable ? (v | bit) : (v & ~bit);
        spin_unlock_irqrestore(&intc_lock, state);
    } else {
        return ERR_INVALID_ARGS;
    }
    return NO_ERROR;
}

status_t mask_interrupt(unsigned int vector) {
    return set_mask(vector, false);
}

status_t unmask_interrupt(unsigned int vector) {
    return set_mask(vector, true);
}

void bcm28xx_send_ipi(unsigned int cpu, unsigned int bit) {
    REG32(LOCAL_MBOX_SET(cpu, 0)) = 1u << bit;
}

static inline void dispatch(unsigned int vector) {
    if (handlers[vector].handler)
        handlers[vector].handler(handlers[vector].arg);
}

static void dispatch_bits(uint32_t pending, unsigned int base) {
    while (pending) {
        unsigned int bit = (unsigned int)__builtin_ctz(pending);
        pending &= ~(1u << bit);
        dispatch(base + bit);
    }
}

void platform_irq(void *frame);
void platform_irq(void *frame) {
    uint cpu = arch_curr_cpu_num();
    uint32_t source = REG32(LOCAL_IRQ_SOURCE(cpu));

    /* core timers */
    dispatch_bits(source & 0xf, INT_LOCAL(0));

    /* mailbox 0: inter-processor interrupts */
    if (source & (1u << 4)) {
        uint32_t msg = REG32(LOCAL_MBOX_CLR(cpu, 0));
        REG32(LOCAL_MBOX_CLR(cpu, 0)) = msg;
#if WITH_SMP
        if (msg & (1u << MP_IPI_HALT))
            mp_ipi_halt_handler();
        if (msg & (1u << MP_IPI_RESCHEDULE))
            mp_ipi_reschedule_handler();
#endif
    }

    /* peripherals behind the BCM2835 controller */
    if (source & (1u << 8)) {
        dispatch_bits(REG32(IRQ_PENDING1), INT_GPU(0));
        dispatch_bits(REG32(IRQ_PENDING2), INT_GPU(32));
        dispatch_bits(REG32(IRQ_BASIC_PENDING) & 0xff, INT_BASIC(0));
    }
}
