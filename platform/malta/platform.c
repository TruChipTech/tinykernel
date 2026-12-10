/* TinyKernel - MIPS Malta platform (QEMU -M malta) */
#include <platform.h>
#include <arch.h>
#include <arch/mips.h>
#include <dev/uart/ns16550.h>
#include <tk/debug.h>
#include <tk/err.h>
#include <tk/reg.h>

/* everything below is addressed through kseg1 (uncached) */
#define KSEG1(pa)     (0xa0000000u + (pa))
#define ISA_IO_BASE   KSEG1(0x18000000) /* PCI/ISA i/o space, as set up by YAMON / QEMU's loader */
#define GT_BASE       KSEG1(0x1be00000) /* GT-64120 registers */
#define GT_PCI0_CFGADDR 0xcf8
#define GT_PCI0_CFGDATA 0xcfc
#define MALTA_SOFTRES KSEG1(0x1f000500)
#define SOFTRES_GORESET 0x42

#define UART0_PORT  0x3f8
#define UART0_IRQ   4
#define PIC1_PORT   0x20
#define PIC2_PORT   0xa0
#define PIT_PORT    0x40
#define PIT_HZ      1193182u
#define PIC_CASCADE 2
#define NUM_IRQS    16

#define CPU_IRQ_I8259 2 /* the south bridge interrupt output is wired to HW0 */

#define PIIX4_SLOT   10
#define PIIX4_PM_FN  3
#define PIIX4_PMBA   0x40
#define PIIX4_PMREGMISC 0x80
#define PM_IO_BASE   0x1000
#define PM1_CNT      4
#define PM1_CNT_SLP_EN 0x2000

#define DEFAULT_COUNT_HZ 100000000u

/* ISA and PCI are little endian buses */
static inline uint16_t swap16(uint16_t v) {
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    return __builtin_bswap16(v);
#else
    return v;
#endif
}
static inline uint32_t swap32(uint32_t v) {
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    return __builtin_bswap32(v);
#else
    return v;
#endif
}

static inline uint8_t inb(unsigned port) { return REG8(ISA_IO_BASE + port); }
static inline void outb(unsigned port, uint8_t v) { REG8(ISA_IO_BASE + port) = v; }
static inline void outw(unsigned port, uint16_t v) { REG16(ISA_IO_BASE + port) = swap16(v); }

/* ---- i8259 interrupt controllers ---- */

static struct {
    int_handler handler;
    void *arg;
} handlers[NUM_IRQS];
static uint16_t pic_mask = 0xffff & ~(1u << PIC_CASCADE);

static void pic_write_mask(void) {
    outb(PIC1_PORT + 1, (uint8_t)pic_mask);
    outb(PIC2_PORT + 1, (uint8_t)(pic_mask >> 8));
}

static void pic_init(void) {
    outb(PIC1_PORT, 0x11);     /* ICW1: edge triggered, cascade, ICW4 follows */
    outb(PIC1_PORT + 1, 0x00); /* ICW2: vector base (unused: we poll) */
    outb(PIC1_PORT + 1, 1u << PIC_CASCADE);
    outb(PIC1_PORT + 1, 0x01); /* ICW4: 8086 mode */
    outb(PIC2_PORT, 0x11);
    outb(PIC2_PORT + 1, 0x08);
    outb(PIC2_PORT + 1, PIC_CASCADE);
    outb(PIC2_PORT + 1, 0x01);
    pic_write_mask();
}

/* OCW3 poll command: acknowledges and returns the highest priority request */
static int pic_poll(unsigned port) {
    outb(port, 0x0c);
    uint8_t v = inb(port);
    return (v & 0x80) ? (v & 7) : -1;
}

void platform_irq(uint32_t pending) {
    if (!(pending & (1u << CPU_IRQ_I8259)))
        return;

    int irq = pic_poll(PIC1_PORT);
    if (irq < 0)
        return; /* spurious */
    if (irq == PIC_CASCADE) {
        int slave = pic_poll(PIC2_PORT);
        if (slave < 0) {
            outb(PIC1_PORT, 0x60 | PIC_CASCADE);
            return;
        }
        irq = 8 + slave;
    }

    if (handlers[irq].handler)
        handlers[irq].handler(handlers[irq].arg);
    else
        mask_interrupt((unsigned int)irq);

    /* specific end of interrupt */
    if (irq >= 8) {
        outb(PIC2_PORT, 0x60 | (irq & 7));
        outb(PIC1_PORT, 0x60 | PIC_CASCADE);
    } else {
        outb(PIC1_PORT, 0x60 | irq);
    }
}

void register_int_handler(unsigned int vector, int_handler handler, void *arg) {
    if (vector >= NUM_IRQS || vector == PIC_CASCADE)
        panic("register_int_handler: bad vector %u\n", vector);
    handlers[vector].handler = handler;
    handlers[vector].arg = arg;
}

static status_t pic_set_masked(unsigned int vector, bool masked) {
    if (vector >= NUM_IRQS || vector == PIC_CASCADE)
        return ERR_INVALID_ARGS;
    bool was_disabled = arch_ints_disabled();
    arch_disable_ints();
    if (masked)
        pic_mask |= (uint16_t)(1u << vector);
    else
        pic_mask &= (uint16_t)~(1u << vector);
    pic_write_mask();
    if (!was_disabled)
        arch_enable_ints();
    return NO_ERROR;
}

status_t mask_interrupt(unsigned int vector) {
    return pic_set_masked(vector, true);
}

status_t unmask_interrupt(unsigned int vector) {
    return pic_set_masked(vector, false);
}

/* ---- timer calibration ---- */

static uint16_t pit_read(void) {
    outb(PIT_PORT + 3, 0x00); /* latch channel 0 */
    uint8_t lo = inb(PIT_PORT);
    return (uint16_t)(lo | (inb(PIT_PORT) << 8));
}

/*
 * The rate of the CP0 Count register depends on the core (and on the QEMU
 * version), so measure it against the i8254, whose 1.193182 MHz input is
 * fixed.  Returns 0 if the PIT does not seem to run.
 */
static uint32_t calibrate_once(void) {
    const uint32_t span = PIT_HZ / 100; /* 10 ms */

    uint16_t start = pit_read();
    uint32_t spin = 0;
    while (pit_read() == start) /* settle on an edge */
        if (++spin > 1000000)
            return 0;
    start = pit_read();
    uint32_t c0 = mips_c0_read(MIPS_C0_COUNT);
    uint32_t elapsed, c1;
    spin = 0;
    do {
        elapsed = (uint16_t)(start - pit_read()); /* counts down */
        c1 = mips_c0_read(MIPS_C0_COUNT);
        if (++spin > 100000000)
            return 0;
    } while (elapsed < span);

    return (uint32_t)((uint64_t)(c1 - c0) * PIT_HZ / elapsed);
}

static uint32_t calibrate_count(void) {
    uint32_t s[3];

    outb(PIT_PORT + 3, 0x34); /* channel 0, lo/hi, mode 2, binary */
    outb(PIT_PORT, 0);        /* reload 65536 */
    outb(PIT_PORT, 0);

    /*
     * Median of three: a single sample can be off when the two clocks are
     * not read at the same instant (under emulation the first pass also
     * pays for translating this very code).
     */
    for (int i = 0; i < 3; i++)
        if ((s[i] = calibrate_once()) == 0)
            return 0;
    uint32_t lo = MIN(s[0], MIN(s[1], s[2])), hi = MAX(s[0], MAX(s[1], s[2]));
    uint32_t median = s[0] + s[1] + s[2] - lo - hi;
    /* real clocks are round numbers: snap to the nearest 100 kHz */
    return (median + 50000) / 100000 * 100000;
}

/* ---- PCI configuration space through the GT-64120 (power off only) ---- */

static void pci_config_write32(unsigned dev, unsigned fn, unsigned reg, uint32_t val) {
    /*
     * The address register is little endian.  The data register is not
     * swapped here: in a big endian system the GT-64120 (PCI0_CMD.MByteSwap
     * clear, as the boot loader leaves it) swaps device data itself.
     */
    REG32(GT_BASE + GT_PCI0_CFGADDR) = swap32(0x80000000u | (dev << 11) | (fn << 8) | (reg & 0xfc));
    REG32(GT_BASE + GT_PCI0_CFGDATA) = val;
}

static void piix4_power_off(void) {
    /* map the PIIX4 power management i/o block, then enter soft-off (S5) */
    pci_config_write32(PIIX4_SLOT, PIIX4_PM_FN, PIIX4_PMBA, PM_IO_BASE | 1);
    pci_config_write32(PIIX4_SLOT, PIIX4_PM_FN, PIIX4_PMREGMISC, 1);
    outw(PM_IO_BASE + PM1_CNT, PM1_CNT_SLP_EN);
}

/* ---- platform interface ---- */

void platform_early_init(void) {
    static const struct ns16550_config uart = { .base = ISA_IO_BASE + UART0_PORT };
    ns16550_init_early(&uart);
    pic_init();

    uint32_t hz = calibrate_count();
    mips_timer_init(hz ? hz : DEFAULT_COUNT_HZ);

    /* open the cpu interrupt line of the south bridge */
    mips_c0_write(MIPS_C0_STATUS, mips_c0_read(MIPS_C0_STATUS) | MIPS_STATUS_IM(CPU_IRQ_I8259));
}

void platform_init(void) {
    ns16550_init(UART0_IRQ);
}

void platform_dputc(char c) {
    ns16550_putc(c);
}

int platform_dgetc(char *c) {
    return ns16550_getc(c);
}

void platform_halt(platform_halt_action action, platform_halt_reason reason) {
    arch_disable_ints();
    if (action == HALT_ACTION_SHUTDOWN)
        piix4_power_off();
    else if (action == HALT_ACTION_REBOOT)
        REG32(MALTA_SOFTRES) = SOFTRES_GORESET;
    dprintf(ALWAYS, "system halted\n");
    for (;;)
        arch_idle();
}
