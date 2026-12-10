/* TinyKernel - Goldfish tty (QEMU virtual serial port) */
#include <dev/uart/goldfish_tty.h>
#include <kernel/spinlock.h>
#include <lib/io.h>
#include <tk/reg.h>
#include <platform.h>

#define TTY_PUT_CHAR      0x00
#define TTY_BYTES_READY   0x04
#define TTY_CMD           0x08
#define TTY_DATA_PTR      0x10
#define TTY_DATA_LEN      0x14
#define TTY_DATA_PTR_HIGH 0x18

#define CMD_INT_DISABLE  0
#define CMD_INT_ENABLE   1
#define CMD_WRITE_BUFFER 2
#define CMD_READ_BUFFER  3

static uintptr_t tty_base;
static spin_lock_t rx_lock = SPIN_LOCK_INITIAL_VALUE;
/* the device copies received data straight into guest memory */
static volatile char rx_byte;

void goldfish_tty_init_early(uintptr_t base) {
    tty_base = base;
    REG32(tty_base + TTY_CMD) = CMD_INT_DISABLE;
}

void goldfish_tty_putc(char c) {
    if (tty_base)
        REG32(tty_base + TTY_PUT_CHAR) = (uint8_t)c;
}

int goldfish_tty_getc(char *c) {
    int ret = -1;
    spin_lock_saved_state_t state;

    if (!tty_base)
        return -1;
    spin_lock_irqsave(&rx_lock, state);
    if (REG32(tty_base + TTY_BYTES_READY) > 0) {
        REG32(tty_base + TTY_DATA_PTR_HIGH) = (uint32_t)((uint64_t)(uintptr_t)&rx_byte >> 32);
        REG32(tty_base + TTY_DATA_PTR) = (uint32_t)(uintptr_t)&rx_byte;
        REG32(tty_base + TTY_DATA_LEN) = 1;
        REG32(tty_base + TTY_CMD) = CMD_READ_BUFFER;
        *c = rx_byte;
        ret = 0;
    }
    spin_unlock_irqrestore(&rx_lock, state);
    return ret;
}

static void goldfish_tty_irq(void *arg) {
    char c;
    while (goldfish_tty_getc(&c) == 0)
        console_rx_push(c);
}

void goldfish_tty_init(unsigned int irq) {
    register_int_handler(irq, goldfish_tty_irq, NULL);
    unmask_interrupt(irq);
    REG32(tty_base + TTY_CMD) = CMD_INT_ENABLE;
}
