/*
 * TinyKernel - Stellaris LM3S platform
 *
 * Clocks: the 8 MHz main crystal feeds the PLL (200 MHz after the fixed /2),
 * divided by 4 for a 50 MHz system clock.  The uarts are PL011 compatible.
 */
#include <platform.h>
#include <arch/arm_m.h>
#include <dev/uart/pl011.h>
#include <tk/reg.h>

#define SYSCTL_BASE   0x400FE000
#define SYSCTL_RIS    REG32(SYSCTL_BASE + 0x050)
#define SYSCTL_MISC   REG32(SYSCTL_BASE + 0x058)
#define SYSCTL_RCC    REG32(SYSCTL_BASE + 0x060)
#define SYSCTL_RCGC1  REG32(SYSCTL_BASE + 0x104)
#define SYSCTL_RCGC2  REG32(SYSCTL_BASE + 0x108)

#define RCC_MOSCDIS   (1u << 0)
#define RCC_OSCSRC_M  (3u << 4)
#define RCC_XTAL_M    (0x1fu << 6)
#define RCC_XTAL_8MHZ (0x0eu << 6)
#define RCC_BYPASS    (1u << 11)
#define RCC_PWRDN     (1u << 13)
#define RCC_USESYSDIV (1u << 22)
#define RCC_SYSDIV_M  (0xfu << 23)
#define RCC_SYSDIV_4  (3u << 23)
#define INT_PLLLOCK   (1u << 6)

#define GPIOA_BASE    0x40004000
#define GPIO_AFSEL    0x420
#define GPIO_DEN      0x51c

#define UART0_BASE    0x4000C000
#define UART0_IRQ     5
#define UART_IBRD     0x24
#define UART_FBRD     0x28

#define SYSCLK_HZ     50000000u
#define BAUD          115200u

static void clock_init(void) {
    uint32_t rcc = SYSCTL_RCC;

    /* run from the raw oscillator while the PLL is reconfigured */
    rcc |= RCC_BYPASS;
    rcc &= ~RCC_USESYSDIV;
    SYSCTL_RCC = rcc;

    /* main oscillator, 8 MHz crystal */
    rcc &= ~(RCC_XTAL_M | RCC_OSCSRC_M | RCC_MOSCDIS);
    rcc |= RCC_XTAL_8MHZ;
    SYSCTL_RCC = rcc;

    /* power up the PLL and select the divider */
    SYSCTL_MISC = INT_PLLLOCK;
    rcc &= ~RCC_PWRDN;
    SYSCTL_RCC = rcc;
    rcc = (rcc & ~RCC_SYSDIV_M) | RCC_SYSDIV_4 | RCC_USESYSDIV;
    SYSCTL_RCC = rcc;

    for (int i = 0; i < 100000 && !(SYSCTL_RIS & INT_PLLLOCK); i++)
        ;
    rcc &= ~RCC_BYPASS;
    SYSCTL_RCC = rcc;
}

void platform_early_init(void) {
    clock_init();

    /* uart0 on PA0/PA1 */
    SYSCTL_RCGC1 |= (1u << 0);
    SYSCTL_RCGC2 |= (1u << 0);
    (void)SYSCTL_RCGC2; /* a few cycles for the clocks to come up */
    REG32(GPIOA_BASE + GPIO_AFSEL) |= 0x03;
    REG32(GPIOA_BASE + GPIO_DEN) |= 0x03;

    /* the divisors are latched by the line control write in the driver */
    uint32_t div64 = (SYSCLK_HZ * 4 + BAUD / 2) / BAUD; /* clock / (16 * baud), in 1/64ths */
    REG32(UART0_BASE + UART_IBRD) = div64 / 64;
    REG32(UART0_BASE + UART_FBRD) = div64 % 64;
    pl011_init_early(UART0_BASE);

    arm_m_systick_init(SYSCLK_HZ);
}

void platform_init(void) {
    pl011_init(UART0_IRQ);
}

void platform_dputc(char c) {
    pl011_putc(c);
}

int platform_dgetc(char *c) {
    return pl011_getc(c);
}
