/* TinyKernel - Goldfish interrupt controller */
#include <dev/interrupt/goldfish_pic.h>
#include <kernel/spinlock.h>
#include <tk/debug.h>
#include <tk/err.h>
#include <tk/reg.h>
#include <platform.h>

#ifndef GOLDFISH_PIC_MAX
#define GOLDFISH_PIC_MAX 6
#endif

#define PIC_STATUS(p)      (pic_base + 0x1000 * (p) + 0x00) /* number of pending interrupts */
#define PIC_PENDING(p)     (pic_base + 0x1000 * (p) + 0x04) /* pending and enabled, bitmask */
#define PIC_DISABLE_ALL(p) (pic_base + 0x1000 * (p) + 0x08)
#define PIC_DISABLE(p)     (pic_base + 0x1000 * (p) + 0x0c)
#define PIC_ENABLE(p)      (pic_base + 0x1000 * (p) + 0x10)

static uintptr_t pic_base;
static unsigned int pic_count;
static spin_lock_t pic_lock = SPIN_LOCK_INITIAL_VALUE;

static struct {
    int_handler handler;
    void *arg;
} handlers[GOLDFISH_PIC_MAX * 32];

void goldfish_pic_init(uintptr_t base, unsigned int num_pics) {
    pic_base = base;
    pic_count = MIN(num_pics, GOLDFISH_PIC_MAX);
    for (unsigned int p = 0; p < pic_count; p++)
        REG32(PIC_DISABLE_ALL(p)) = 0;
}

void register_int_handler(unsigned int vector, int_handler handler, void *arg) {
    if (vector >= pic_count * 32)
        panic("register_int_handler: vector %u out of range\n", vector);
    spin_lock_saved_state_t state;
    spin_lock_irqsave(&pic_lock, state);
    handlers[vector].handler = handler;
    handlers[vector].arg = arg;
    spin_unlock_irqrestore(&pic_lock, state);
}

status_t mask_interrupt(unsigned int vector) {
    if (vector >= pic_count * 32)
        return ERR_INVALID_ARGS;
    REG32(PIC_DISABLE(vector / 32)) = 1u << (vector % 32);
    return NO_ERROR;
}

status_t unmask_interrupt(unsigned int vector) {
    if (vector >= pic_count * 32)
        return ERR_INVALID_ARGS;
    REG32(PIC_ENABLE(vector / 32)) = 1u << (vector % 32);
    return NO_ERROR;
}

void goldfish_pic_dispatch(unsigned int pic) {
    if (pic >= pic_count)
        return;
    uint32_t pending = REG32(PIC_PENDING(pic));
    while (pending) {
        unsigned int input = (unsigned int)__builtin_ctz(pending);
        unsigned int vector = GOLDFISH_PIC_IRQ(pic, input);
        pending &= pending - 1;
        if (handlers[vector].handler)
            handlers[vector].handler(handlers[vector].arg);
        else
            REG32(PIC_DISABLE(pic)) = 1u << input; /* nobody will ever quiet it */
    }
}
