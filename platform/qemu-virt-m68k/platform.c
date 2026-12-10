/* TinyKernel - QEMU virt (m68k) platform */
#include <platform.h>
#include <arch.h>
#include <arch/m68k.h>
#include <dev/interrupt/goldfish_pic.h>
#include <dev/timer/goldfish_rtc.h>
#include <dev/uart/goldfish_tty.h>
#include <tk/debug.h>
#include <tk/reg.h>

/*
 * hw/m68k/virt.c: six Goldfish interrupt controllers, controller n (0..5)
 * drives cpu interrupt level n + 1.
 */
#define PIC_BASE   0xff000000
#define PIC_COUNT  6
#define RTC0_BASE  0xff006000
#define RTC0_IRQ   GOLDFISH_PIC_IRQ(5, 0)
#define TTY_BASE   0xff008000
#define TTY_IRQ    GOLDFISH_PIC_IRQ(0, 31)
#define CTRL_BASE  0xff009000

#define CTRL_CMD       0x04
#define CTRL_CMD_RESET 1
#define CTRL_CMD_HALT  2
#define CTRL_CMD_PANIC 3

void platform_irq(unsigned int level) {
    goldfish_pic_dispatch(level - 1);
}

void platform_early_init(void) {
    goldfish_tty_init_early(TTY_BASE);
    goldfish_pic_init(PIC_BASE, PIC_COUNT);
    goldfish_rtc_init(RTC0_BASE, RTC0_IRQ);
}

void platform_init(void) {
    goldfish_tty_init(TTY_IRQ);
}

void platform_dputc(char c) {
    goldfish_tty_putc(c);
}

int platform_dgetc(char *c) {
    return goldfish_tty_getc(c);
}

void platform_halt(platform_halt_action action, platform_halt_reason reason) {
    arch_disable_ints();
    /* the "virt controller" ends or restarts the emulation */
    if (action == HALT_ACTION_SHUTDOWN)
        REG32(CTRL_BASE + CTRL_CMD) = CTRL_CMD_HALT;
    else if (action == HALT_ACTION_REBOOT)
        REG32(CTRL_BASE + CTRL_CMD) = CTRL_CMD_RESET;
    dprintf(ALWAYS, "system halted\n");
    for (;;)
        __asm__ volatile("stop #0x2700");
}
