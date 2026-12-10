# Nordic nRF51 series (Cortex-M0)
LOCAL_DIR := $(GET_LOCAL_DIR)

PLATFORM := nrf51xxx
ARM_CPU := cortex-m0
ARM_M_NUM_IRQS := 32
# the nRF51 has no SysTick: TIMER0 provides the kernel tick instead
ARM_M_USE_SYSTICK := 0
NRF51_TICK_HZ ?= 1000
DEFINES += NRF51_TICK_HZ=$(NRF51_TICK_HZ)

ROMBASE := 0x00000000
MEMBASE := 0x20000000

MODULES += arch/arm-m dev/uart/nrf51
SRCS += $(LOCAL_DIR)/platform.c $(LOCAL_DIR)/timer.c
