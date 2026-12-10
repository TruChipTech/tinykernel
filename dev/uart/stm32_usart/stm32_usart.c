/* TinyKernel - STM32 USART driver (F1/F2/F4 style: SR/DR/BRR/CR1) */
#include <dev/uart/stm32_usart.h>
#include <lib/io.h>
#include <tk/reg.h>
#include <platform.h>

#define USART_SR   0x00
#define USART_DR   0x04
#define USART_BRR  0x08
#define USART_CR1  0x0c

#define SR_RXNE    (1u << 5)
#define SR_TXE     (1u << 7)
#define CR1_RE     (1u << 2)
#define CR1_TE     (1u << 3)
#define CR1_RXNEIE (1u << 5)
#define CR1_UE     (1u << 13)

static uintptr_t usart_base;

void stm32_usart_putc(char c) {
    while (!(REG32(usart_base + USART_SR) & SR_TXE))
        ;
    REG32(usart_base + USART_DR) = (unsigned char)c;
}

int stm32_usart_getc(char *c) {
    if (!(REG32(usart_base + USART_SR) & SR_RXNE))
        return -1;
    *c = (char)(REG32(usart_base + USART_DR) & 0xff); /* reading DR clears RXNE */
    return 0;
}

static void stm32_usart_irq(void *arg) {
    char c;
    while (stm32_usart_getc(&c) == 0)
        console_rx_push(c);
}

void stm32_usart_init_early(uintptr_t base, uint32_t pclk_hz, uint32_t baud) {
    usart_base = base;
    REG32(base + USART_CR1) = 0;
    REG32(base + USART_BRR) = (pclk_hz + baud / 2) / baud; /* oversampling by 16 */
    REG32(base + USART_CR1) = CR1_UE | CR1_TE | CR1_RE;
}

void stm32_usart_init(unsigned int irq) {
    register_int_handler(irq, stm32_usart_irq, NULL);
    REG32(usart_base + USART_CR1) |= CR1_RXNEIE;
    unmask_interrupt(irq);
}
