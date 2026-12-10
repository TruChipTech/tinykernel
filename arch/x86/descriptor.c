/* TinyKernel - x86 descriptor tables: GDT, IDT and (64-bit) TSS */
#include <arch/x86.h>
#include <tk/compiler.h>
#include <tk/types.h>
#include <string.h>

/*
 * Flat segments.  Loaded by the start code (lgdt x86_gdtr).
 *   0x08 kernel code (32-bit build: 32-bit segment, 64-bit build: long mode)
 *   0x10 kernel data
 *   0x18 TSS (64-bit build only, two slots)
 */
uint64_t x86_gdt[5] = {
    0,
#if ARCH_X86_64
    0x00209a0000000000ULL,
#else
    0x00cf9a000000ffffULL,
#endif
    0x00cf92000000ffffULL,
    0,
    0,
};

extern const uintptr_t x86_isr_table[256];

#if ARCH_X86_64
struct idt_gate {
    uint16_t offset_lo;
    uint16_t selector;
    uint8_t ist;
    uint8_t type;
    uint16_t offset_mid;
    uint32_t offset_hi;
    uint32_t reserved;
} __PACKED;

struct tss64 {
    uint32_t reserved0;
    uint64_t rsp[3];
    uint64_t reserved1;
    uint64_t ist[7];
    uint64_t reserved2;
    uint16_t reserved3;
    uint16_t iomap_base;
} __PACKED;

static struct tss64 tss;
/* faults that must not run on a possibly broken stack get their own */
#define FAULT_STACK_SIZE 4096
static uint8_t fault_stack[2][FAULT_STACK_SIZE] __ALIGNED(16);
#else
struct idt_gate {
    uint16_t offset_lo;
    uint16_t selector;
    uint8_t zero;
    uint8_t type;
    uint16_t offset_hi;
} __PACKED;
#endif

static struct idt_gate idt[256];

struct table_ptr {
    uint16_t limit;
    uintptr_t base;
} __PACKED;

static void set_gate(unsigned vector, unsigned ist) {
    uintptr_t handler = x86_isr_table[vector];
    struct idt_gate *g = &idt[vector];
    g->offset_lo = (uint16_t)handler;
    g->selector = X86_CODE_SELECTOR;
    g->type = 0x8e; /* present, ring 0, interrupt gate: entered with IF clear */
#if ARCH_X86_64
    g->ist = (uint8_t)ist;
    g->offset_mid = (uint16_t)(handler >> 16);
    g->offset_hi = (uint32_t)(handler >> 32);
    g->reserved = 0;
#else
    g->zero = 0;
    g->offset_hi = (uint16_t)(handler >> 16);
#endif
}

void x86_descriptor_init(void) {
    for (unsigned i = 0; i < 256; i++)
        set_gate(i, 0);

#if ARCH_X86_64
    /* a double fault (e.g. kernel stack overflow) and NMI run on known good stacks */
    memset(&tss, 0, sizeof(tss));
    tss.ist[0] = (uint64_t)&fault_stack[0][FAULT_STACK_SIZE];
    tss.ist[1] = (uint64_t)&fault_stack[1][FAULT_STACK_SIZE];
    tss.iomap_base = sizeof(tss);
    set_gate(8, 1);
    set_gate(2, 2);

    uint64_t base = (uint64_t)&tss;
    uint64_t limit = sizeof(tss) - 1;
    x86_gdt[3] = limit | ((base & 0xffffff) << 16) | (0x89ULL << 40) | (((base >> 24) & 0xff) << 56);
    x86_gdt[4] = base >> 32;
    __asm__ volatile("ltr %w0" : : "r"((uint16_t)X86_TSS_SELECTOR));
#endif

    struct table_ptr idtr = { sizeof(idt) - 1, (uintptr_t)idt };
    __asm__ volatile("lidt %0" : : "m"(idtr));
}
