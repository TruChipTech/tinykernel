/* TinyKernel - PC platform */
#include <platform.h>
#include <platform/pc.h>
#include <arch.h>
#include <arch/x86.h>
#include <dev/uart/ns16550.h>
#include <lib/heap.h>
#include <tk/debug.h>

#define MULTIBOOT_BOOTLOADER_MAGIC 0x2badb002u
#define MB_INFO_MEMORY  (1u << 0)
#define MB_INFO_MMAP    (1u << 6)

struct multiboot_info {
    uint32_t flags;
    uint32_t mem_lower;   /* KiB below 1 MiB */
    uint32_t mem_upper;   /* KiB above 1 MiB */
    uint32_t boot_device;
    uint32_t cmdline;
    uint32_t mods_count;
    uint32_t mods_addr;
    uint32_t syms[4];
    uint32_t mmap_length;
    uint32_t mmap_addr;
};

struct multiboot_mmap_entry {
    uint32_t size;        /* of the rest of the entry */
    uint64_t addr;
    uint64_t len;
    uint32_t type;        /* 1 = usable RAM */
} __PACKED;

extern char _end[], _end_of_ram[];

/* identity mapping covers 4 GiB; keep the last page out to avoid wrap-around */
#define MAX_RAM_TOP 0xfffff000ULL

static uintptr_t ram_top;

void pc_timer_describe(void);

/*
 * Find the end of the usable RAM region the kernel was loaded into.  Must
 * run before the heap is set up: boot loaders tend to put this information
 * right behind the image, where the heap is about to start.
 */
static void detect_memory(void) {
    uint64_t top = 0;
    uintptr_t kernel_end = (uintptr_t)_end;

    if (x86_multiboot_magic == MULTIBOOT_BOOTLOADER_MAGIC && x86_multiboot_info) {
        const struct multiboot_info *mbi = (const struct multiboot_info *)(uintptr_t)x86_multiboot_info;
        if (mbi->flags & MB_INFO_MMAP) {
            uintptr_t p = mbi->mmap_addr, end = mbi->mmap_addr + mbi->mmap_length;
            while (p + sizeof(struct multiboot_mmap_entry) <= end) {
                const struct multiboot_mmap_entry *e = (const struct multiboot_mmap_entry *)p;
                if (e->type == 1 && e->addr <= kernel_end && e->addr + e->len > kernel_end)
                    top = e->addr + e->len;
                p += e->size + sizeof(e->size);
            }
        }
        if (!top && (mbi->flags & MB_INFO_MEMORY))
            top = 0x100000ULL + (uint64_t)mbi->mem_upper * 1024;
    }
    if (!top)
        top = (uintptr_t)_end_of_ram; /* no boot information: trust the build configuration */
    if (top > MAX_RAM_TOP)
        top = MAX_RAM_TOP;
    ram_top = (uintptr_t)top & ~(uintptr_t)0xfff;
}

/* the heap: from the end of the image to the top of RAM (overrides the weak default) */
void platform_heap_region(void **base, size_t *len) {
    *base = _end;
    *len = ram_top - (uintptr_t)_end;
}

void platform_early_init(void) {
    static const struct ns16550_config uart = {
        .base = COM1_BASE, .port_io = true, .clock = COM1_CLOCK, .baud = 115200,
    };
    ns16550_init_early(&uart);
    vga_init();

    detect_memory();
    /* from here on, touching anything above RAM that was not asked for faults */
    x86_mmu_set_ram_top(ram_top);

    pc_interrupts_init();
    pc_timer_init();
}

void platform_init(void) {
    dprintf(INFO, "memory: %lu MiB usable, top of ram %#lx\n", (unsigned long)(ram_top >> 20),
            (unsigned long)ram_top);
    pc_timer_describe();
    ns16550_init(INT_COM1);
}

void platform_dputc(char c) {
    ns16550_putc(c);
    vga_putc(c);
}

int platform_dgetc(char *c) {
    return ns16550_getc(c);
}

void platform_halt(platform_halt_action action, platform_halt_reason reason) {
    arch_disable_ints();
    switch (action) {
        case HALT_ACTION_SHUTDOWN:
            /*
             * Under QEMU, report failures through the isa-debug-exit device
             * (if present): the emulator exits with status (code << 1) | 1.
             */
            if (reason == HALT_REASON_TEST_FAIL || reason == HALT_REASON_SW_PANIC)
                outpd(0xf4, 1);
            outpw(0x604, 0x2000);  /* QEMU (PIIX4 ACPI) soft off */
            outpw(0xb004, 0x2000); /* Bochs / old QEMU */
            outpw(0x4004, 0x3400); /* VirtualBox */
            /* the emulator acts on the request asynchronously: give it a moment */
            for (int i = 0; i < 100000; i++)
                (void)inp(0x80);
            break;
        case HALT_ACTION_REBOOT: {
            /* pulse the cpu reset line through the keyboard controller */
            for (int i = 0; i < 100000 && (inp(0x64) & 0x02); i++)
                ;
            outp(0x64, 0xfe);
            for (volatile int i = 0; i < 1000000; i++)
                ;
            /* still here: triple fault */
            struct { uint16_t limit; uintptr_t base; } __PACKED null_idt = { 0, 0 };
            __asm__ volatile("lidt %0; int3" : : "m"(null_idt));
            break;
        }
        default:
            break;
    }
    dprintf(ALWAYS, "system halted\n");
    for (;;)
        arch_idle();
}
