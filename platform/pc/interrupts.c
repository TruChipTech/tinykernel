/*
 * TinyKernel - PC interrupt controllers
 *
 * External interrupts come through the pair of 8259A PICs (remapped to
 * vectors 32-47).  If the cpu has a local APIC it is enabled in "virtual
 * wire" mode: PIC interrupts pass through LINT0, and the APIC's own timer
 * is used as the kernel's one-shot timer.
 */
#include <platform.h>
#include <platform/pc.h>
#include <arch/x86.h>
#include <kernel/spinlock.h>
#include <tk/debug.h>
#include <tk/err.h>
#include <tk/reg.h>

#define PIC1_CMD   0x20
#define PIC1_DATA  0x21
#define PIC2_CMD   0xa0
#define PIC2_DATA  0xa1
#define PIC_EOI    0x20
#define PIC_READ_ISR 0x0b

#define MSR_APIC_BASE 0x1b
#define LAPIC_ID       0x020
#define LAPIC_EOI      0x0b0
#define LAPIC_SVR      0x0f0
#define LAPIC_LVT_TIMER 0x320
#define LAPIC_LVT_LINT0 0x350
#define LAPIC_LVT_LINT1 0x360
#define LAPIC_LVT_ERROR 0x370

static struct {
    int_handler handler;
    void *arg;
} handlers[PC_NUM_INTS];

static spin_lock_t lock = SPIN_LOCK_INITIAL_VALUE;
static uint16_t pic_mask = 0xffff;
static uintptr_t lapic_base;

bool pc_lapic_present(void) {
    return lapic_base != 0;
}

uint32_t lapic_read(unsigned reg) {
    return REG32(lapic_base + reg);
}

void lapic_write(unsigned reg, uint32_t val) {
    REG32(lapic_base + reg) = val;
}

static void pic_write_mask(void) {
    outp(PIC1_DATA, (uint8_t)pic_mask);
    outp(PIC2_DATA, (uint8_t)(pic_mask >> 8));
}

static void pic_init(void) {
    /* ICW1: edge triggered, cascade, expect ICW4 */
    outp(PIC1_CMD, 0x11);
    outp(PIC2_CMD, 0x11);
    /* ICW2: vector offsets */
    outp(PIC1_DATA, X86_INT_PLATFORM_BASE);
    outp(PIC2_DATA, X86_INT_PLATFORM_BASE + 8);
    /* ICW3: slave on IRQ 2 */
    outp(PIC1_DATA, 0x04);
    outp(PIC2_DATA, 0x02);
    /* ICW4: 8086 mode */
    outp(PIC1_DATA, 0x01);
    outp(PIC2_DATA, 0x01);
    /* everything masked except the cascade input */
    pic_mask = 0xffff & ~(1u << 2);
    pic_write_mask();
}

static void lapic_init(void) {
    if (!(x86_cpu_features() & X86_CPUID_FEAT_EDX_APIC))
        return;
    uint64_t base = x86_rdmsr(MSR_APIC_BASE);
    if (!(base & (1 << 11)) || (base & (1 << 10))) /* disabled, or in x2apic mode */
        return;
    if ((base >> 32) != 0)
        return;
    lapic_base = (uintptr_t)(base & 0xfffff000u);
    x86_mmu_map_device(lapic_base, 0x1000);

    lapic_write(LAPIC_LVT_TIMER, 1u << 16);                  /* masked until the timer driver wants it */
    lapic_write(LAPIC_LVT_ERROR, 1u << 16);
    lapic_write(LAPIC_LVT_LINT0, 0x700);                     /* ExtINT: the 8259s */
    lapic_write(LAPIC_LVT_LINT1, 0x400);                     /* NMI */
    lapic_write(LAPIC_SVR, 0x100 | (INT_APIC_SPURIOUS + 32)); /* software enable */
}

void pc_interrupts_init(void) {
    pic_init();
    lapic_init();
}

void register_int_handler(unsigned int vector, int_handler handler, void *arg) {
    if (vector >= PC_NUM_INTS)
        panic("register_int_handler: vector %u out of range\n", vector);
    spin_lock_saved_state_t state;
    spin_lock_irqsave(&lock, state);
    handlers[vector].handler = handler;
    handlers[vector].arg = arg;
    spin_unlock_irqrestore(&lock, state);
}

status_t mask_interrupt(unsigned int vector) {
    if (vector >= 16)
        return (vector < PC_NUM_INTS) ? NO_ERROR : ERR_INVALID_ARGS; /* local APIC sources: per-LVT */
    spin_lock_saved_state_t state;
    spin_lock_irqsave(&lock, state);
    pic_mask |= (uint16_t)(1u << vector);
    pic_write_mask();
    spin_unlock_irqrestore(&lock, state);
    return NO_ERROR;
}

status_t unmask_interrupt(unsigned int vector) {
    if (vector >= 16)
        return (vector < PC_NUM_INTS) ? NO_ERROR : ERR_INVALID_ARGS;
    spin_lock_saved_state_t state;
    spin_lock_irqsave(&lock, state);
    pic_mask &= (uint16_t)~(1u << vector);
    pic_write_mask();
    spin_unlock_irqrestore(&lock, state);
    return NO_ERROR;
}

/* is 'irq' really in service?  (the 8259 reports glitches as IRQ 7 / 15) */
static bool pic_in_service(unsigned irq) {
    uint16_t cmd = (irq < 8) ? PIC1_CMD : PIC2_CMD;
    outp(cmd, PIC_READ_ISR);
    return (inp(cmd) & (1u << (irq & 7))) != 0;
}

void platform_irq(struct x86_iframe *frame) {
    unsigned int vector = (unsigned int)frame->vector - X86_INT_PLATFORM_BASE;

    if (vector < 16) {
        if ((vector == 7 || vector == 15) && !pic_in_service(vector)) {
            /* spurious: no EOI for the chip that raised it, but the master saw the cascade */
            if (vector == 15)
                outp(PIC1_CMD, PIC_EOI);
            return;
        }
        if (handlers[vector].handler)
            handlers[vector].handler(handlers[vector].arg);
        if (vector >= 8)
            outp(PIC2_CMD, PIC_EOI);
        outp(PIC1_CMD, PIC_EOI);
        return;
    }

    if (vector < PC_NUM_INTS && handlers[vector].handler)
        handlers[vector].handler(handlers[vector].arg);
    /* a spurious APIC interrupt must not be acknowledged */
    if (vector != INT_APIC_SPURIOUS && lapic_base)
        lapic_write(LAPIC_EOI, 0);
}
