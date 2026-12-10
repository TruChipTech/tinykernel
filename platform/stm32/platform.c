/*
 * TinyKernel - STM32 F1/F2/F4 platform
 *
 * Console: USART1 on PA9 (tx) / PA10 (rx), 115200 8n1.
 */
#include <platform.h>
#include <arch/arm_m.h>
#include <dev/uart/stm32_usart.h>
#include <tk/reg.h>

#define USART1_IRQ 37
#define BAUD 115200

#if STM32F1XX
#define RCC_BASE      0x40021000
#define RCC_APB2ENR   REG32(RCC_BASE + 0x18)
#define GPIOA_BASE    0x40010800
#define GPIOA_CRH     REG32(GPIOA_BASE + 0x04)
#define USART1_BASE   0x40013800

static void console_pins_init(void) {
    RCC_APB2ENR |= (1u << 0) | (1u << 2) | (1u << 14); /* AFIO, GPIOA, USART1 */
    /* PA9: alternate function push-pull 50 MHz, PA10: floating input */
    GPIOA_CRH = (GPIOA_CRH & ~0x00000ff0u) | 0x000004b0u;
}
#elif STM32F2XX || STM32F4XX
#define RCC_BASE      0x40023800
#define RCC_AHB1ENR   REG32(RCC_BASE + 0x30)
#define RCC_APB2ENR   REG32(RCC_BASE + 0x44)
#define GPIOA_BASE    0x40020000
#define GPIOA_MODER   REG32(GPIOA_BASE + 0x00)
#define GPIOA_AFRH    REG32(GPIOA_BASE + 0x24)
#define USART1_BASE   0x40011000

static void console_pins_init(void) {
    RCC_AHB1ENR |= (1u << 0); /* GPIOA */
    RCC_APB2ENR |= (1u << 4); /* USART1 */
    /* PA9/PA10: alternate function 7 */
    GPIOA_MODER = (GPIOA_MODER & ~(0xfu << 18)) | (0xau << 18);
    GPIOA_AFRH = (GPIOA_AFRH & ~(0xffu << 4)) | (0x77u << 4);
}
#else
#error "unknown STM32 family"
#endif

void platform_early_init(void) {
    console_pins_init();
    stm32_usart_init_early(USART1_BASE, STM32_PCLK_HZ, BAUD);
    arm_m_systick_init(STM32_SYSCLK_HZ);
}

void platform_init(void) {
    stm32_usart_init(USART1_IRQ);
}

void platform_dputc(char c) {
    stm32_usart_putc(c);
}

int platform_dgetc(char *c) {
    return stm32_usart_getc(c);
}
