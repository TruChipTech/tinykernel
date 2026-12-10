/* TinyKernel - ARM GICv2 driver (also drives a GICv3 in v2-compatible mode) */
#include <dev/interrupt/arm_gic.h>
#include <kernel/spinlock.h>
#include <tk/debug.h>
#include <tk/err.h>
#include <tk/reg.h>
#include <platform.h>

#ifndef GIC_MAX_INT
#define GIC_MAX_INT 288
#endif

#define GICD_CTLR           0x000
#define GICD_TYPER          0x004
#define GICD_IGROUPR(n)     (0x080 + (n) * 4)
#define GICD_ISENABLER(n)   (0x100 + (n) * 4)
#define GICD_ICENABLER(n)   (0x180 + (n) * 4)
#define GICD_ICPENDR(n)     (0x280 + (n) * 4)
#define GICD_IPRIORITYR(n)  (0x400 + (n) * 4)
#define GICD_ITARGETSR(n)   (0x800 + (n) * 4)
#define GICD_ICFGR(n)       (0xc00 + (n) * 4)
#define GICD_SGIR           0xf00

#define GICC_CTLR           0x00
#define GICC_PMR            0x04
#define GICC_BPR            0x08
#define GICC_IAR            0x0c
#define GICC_EOIR           0x10

static uintptr_t gicd, gicc;
static unsigned int num_ints;
static spin_lock_t gic_lock = SPIN_LOCK_INITIAL_VALUE;

static struct {
    int_handler handler;
    void *arg;
} handlers[GIC_MAX_INT];

void arm_gic_init_percpu(void) {
    /* SGIs/PPIs are banked per cpu: mid priority, PPIs off until unmasked */
    REG32(gicd + GICD_ICENABLER(0)) = 0xffff0000;
    REG32(gicd + GICD_ISENABLER(0)) = 0x0000ffff;
    for (unsigned i = 0; i < 8; i++)
        REG32(gicd + GICD_IPRIORITYR(i)) = 0xa0a0a0a0;
    REG32(gicc + GICC_PMR) = 0xf0;
    REG32(gicc + GICC_BPR) = 0;
    REG32(gicc + GICC_CTLR) = 1;
}

void arm_gic_init(uintptr_t dist_base, uintptr_t cpu_base) {
    gicd = dist_base;
    gicc = cpu_base;

    REG32(gicd + GICD_CTLR) = 0;
    num_ints = ((REG32(gicd + GICD_TYPER) & 0x1f) + 1) * 32;
    if (num_ints > GIC_MAX_INT)
        num_ints = GIC_MAX_INT;

    for (unsigned i = 32; i < num_ints; i += 32) {
        REG32(gicd + GICD_ICENABLER(i / 32)) = 0xffffffff;
        REG32(gicd + GICD_ICPENDR(i / 32)) = 0xffffffff;
    }
    for (unsigned i = 32; i < num_ints; i += 4) {
        REG32(gicd + GICD_IPRIORITYR(i / 4)) = 0xa0a0a0a0;
        REG32(gicd + GICD_ITARGETSR(i / 4)) = 0x01010101; /* route SPIs to cpu 0 */
    }
    REG32(gicd + GICD_CTLR) = 1;
    arm_gic_init_percpu();
}

void register_int_handler(unsigned int vector, int_handler handler, void *arg) {
    if (vector >= GIC_MAX_INT)
        panic("register_int_handler: vector %u out of range\n", vector);
    spin_lock_saved_state_t state;
    spin_lock_irqsave(&gic_lock, state);
    handlers[vector].handler = handler;
    handlers[vector].arg = arg;
    spin_unlock_irqrestore(&gic_lock, state);
}

status_t mask_interrupt(unsigned int vector) {
    if (vector >= num_ints)
        return ERR_INVALID_ARGS;
    REG32(gicd + GICD_ICENABLER(vector / 32)) = 1u << (vector % 32);
    return NO_ERROR;
}

status_t unmask_interrupt(unsigned int vector) {
    if (vector >= num_ints)
        return ERR_INVALID_ARGS;
    REG32(gicd + GICD_ISENABLER(vector / 32)) = 1u << (vector % 32);
    return NO_ERROR;
}

void arm_gic_send_sgi(unsigned int sgi, uint32_t cpu_mask) {
    REG32(gicd + GICD_SGIR) = ((cpu_mask & 0xff) << 16) | (sgi & 0xf);
}

/* called from the arch irq entry; the frame type is arch specific */
void platform_irq(void *frame);
void platform_irq(void *frame) {
    for (;;) {
        uint32_t iar = REG32(gicc + GICC_IAR);
        unsigned int vector = iar & 0x3ff;
        if (vector >= 1020) /* spurious: nothing (more) pending */
            break;
        if (vector < GIC_MAX_INT && handlers[vector].handler)
            handlers[vector].handler(handlers[vector].arg);
        REG32(gicc + GICC_EOIR) = iar;
    }
}
