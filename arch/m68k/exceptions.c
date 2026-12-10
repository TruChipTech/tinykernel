/* TinyKernel - m68k trap dispatch */
#include <arch.h>
#include <arch/m68k.h>
#include <kernel/thread.h>
#include <tk/debug.h>
#include <platform.h>

static const char *const exception_names[] = {
    [0] = "reset", [1] = "reset", [2] = "access fault", [3] = "address error",
    [4] = "illegal instruction", [5] = "integer divide by zero", [6] = "CHK instruction",
    [7] = "TRAPV instruction", [8] = "privilege violation", [9] = "trace",
    [10] = "line A emulator", [11] = "line F emulator", [13] = "coprocessor protocol violation",
    [14] = "format error", [15] = "uninitialized interrupt", [24] = "spurious interrupt",
};

static uint32_t be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

/* size of the cpu's exception frame for each format, 0 = unknown */
static const uint8_t frame_size[16] = {
    [0x0] = 8, [0x1] = 8, [0x2] = 12, [0x3] = 12, [0x4] = 16, [0x7] = 60, [0x9] = 20, [0xa] = 32, [0xb] = 92,
};

static void dump_iframe(const struct m68k_iframe *f) {
    unsigned int format = f->fmtvec >> 12;
    uint32_t sp = (uint32_t)(uintptr_t)&f->sr + frame_size[format];

    printf("pc  %08x  sr  %04x  format %x  vector %u\n", (unsigned int)f->pc, f->sr, format, (f->fmtvec & 0xfff) >> 2);
    printf("d0  %08x  d1  %08x  d2  %08x  d3  %08x\n", (unsigned int)f->d[0], (unsigned int)f->d[1],
           (unsigned int)f->d[2], (unsigned int)f->d[3]);
    printf("d4  %08x  d5  %08x  d6  %08x  d7  %08x\n", (unsigned int)f->d[4], (unsigned int)f->d[5],
           (unsigned int)f->d[6], (unsigned int)f->d[7]);
    printf("a0  %08x  a1  %08x  a2  %08x  a3  %08x\n", (unsigned int)f->a[0], (unsigned int)f->a[1],
           (unsigned int)f->a[2], (unsigned int)f->a[3]);
    printf("a4  %08x  a5  %08x  a6  %08x  sp  %08x\n", (unsigned int)f->a[4], (unsigned int)f->a[5],
           (unsigned int)f->a[6], (unsigned int)sp);
}

static void m68k_exception(struct m68k_iframe *frame, unsigned int vector) {
    const char *what = NULL;
    unsigned int format = frame->fmtvec >> 12;

    if (vector < countof(exception_names))
        what = exception_names[vector];
    if (!what)
        what = (vector >= 32 && vector < 48) ? "TRAP instruction" : "unexpected exception";

    tk_panicking = 1; /* get the dump out even if the console lock is held */
    printf("\n%s: vector %u pc %#x\n", what, vector, (unsigned int)frame->pc);
    if (format == 7) /* 68040 access error: effective address, ssw, writebacks, fault address */
        printf("fault address %08x  ssw %04x\n", (unsigned int)be32(frame->extra + 12),
               (frame->extra[4] << 8) | frame->extra[5]);
    else if (format == 2 || format == 3)
        printf("address %08x\n", (unsigned int)be32(frame->extra));
    dump_iframe(frame);
    tk_panicking = 0;
    panic("unhandled %s at pc %#x\n", what, (unsigned int)frame->pc);
}

void m68k_trap(struct m68k_iframe *frame) {
    unsigned int vector = (frame->fmtvec & 0xfff) >> 2;

    if (vector <= M68K_VEC_AUTOVEC_BASE || vector > M68K_VEC_AUTOVEC_LAST) {
        m68k_exception(frame, vector);
        return;
    }

    tk_irq_enter();
    platform_irq(vector - M68K_VEC_AUTOVEC_BASE);
    if (tk_irq_exit())
        thread_preempt();
}
