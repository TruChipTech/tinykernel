/* TinyKernel - NS16550 uart driver */
#include <dev/uart/ns16550.h>
#include <lib/io.h>
#include <tk/reg.h>
#include <platform.h>

#define REG_RBR 0 /* read */
#define REG_THR 0 /* write */
#define REG_DLL 0 /* DLAB = 1 */
#define REG_IER 1
#define REG_DLM 1 /* DLAB = 1 */
#define REG_IIR 2 /* read */
#define REG_FCR 2 /* write */
#define REG_LCR 3
#define REG_MCR 4
#define REG_LSR 5

#define LSR_DR   0x01
#define LSR_THRE 0x20

static struct ns16550_config uart;

#if ARCH_X86
static inline uint8_t port_in(uint16_t port) {
    uint8_t v;
    __asm__ volatile("inb %1, %0" : "=a"(v) : "Nd"(port));
    return v;
}
static inline void port_out(uint16_t port, uint8_t v) {
    __asm__ volatile("outb %0, %1" : : "a"(v), "Nd"(port));
}
#endif

static inline uint8_t rd(unsigned reg) {
#if ARCH_X86
    if (uart.port_io)
        return port_in((uint16_t)(uart.base + reg));
#endif
    return REG8(uart.base + ((uintptr_t)reg << uart.reg_shift));
}

static inline void wr(unsigned reg, uint8_t v) {
#if ARCH_X86
    if (uart.port_io) {
        port_out((uint16_t)(uart.base + reg), v);
        return;
    }
#endif
    REG8(uart.base + ((uintptr_t)reg << uart.reg_shift)) = v;
}

void ns16550_putc(char c) {
    while (!(rd(REG_LSR) & LSR_THRE))
        ;
    wr(REG_THR, (uint8_t)c);
}

int ns16550_getc(char *c) {
    if (!(rd(REG_LSR) & LSR_DR))
        return -1;
    *c = (char)rd(REG_RBR);
    return 0;
}

static void ns16550_irq(void *arg) {
    char c;
    while (ns16550_getc(&c) == 0)
        console_rx_push(c);
}

void ns16550_init_early(const struct ns16550_config *cfg) {
    uart = *cfg;
    wr(REG_IER, 0);
    if (uart.clock && uart.baud) {
        uint32_t div = uart.clock / (16 * uart.baud);
        wr(REG_LCR, 0x80);
        wr(REG_DLL, (uint8_t)div);
        wr(REG_DLM, (uint8_t)(div >> 8));
    }
    wr(REG_LCR, 0x03); /* 8n1 */
    wr(REG_FCR, 0x07); /* enable + clear fifos */
    wr(REG_MCR, 0x0b); /* DTR, RTS, OUT2 (gates the irq line on PCs) */
}

void ns16550_init(unsigned int irq) {
    register_int_handler(irq, ns16550_irq, NULL);
    wr(REG_IER, 0x01); /* received data available */
    unmask_interrupt(irq);
}
