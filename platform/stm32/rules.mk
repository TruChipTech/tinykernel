# Code shared by the STM32 F1/F2/F4 platforms.  Pulled in by
# platform/stm32f1xx, platform/stm32f2xx and platform/stm32f4xx.
LOCAL_DIR := $(GET_LOCAL_DIR)

ROMBASE := 0x08000000
MEMBASE := 0x20000000

# Clock the cpu (and SysTick) runs from, and the clock of the console usart.
# The targets set these; see docs for why no PLL setup is done here.
ifeq ($(STM32_SYSCLK_HZ),)
$(error the target must set STM32_SYSCLK_HZ)
endif
STM32_PCLK_HZ ?= $(STM32_SYSCLK_HZ)

DEFINES += STM32_SYSCLK_HZ=$(STM32_SYSCLK_HZ) STM32_PCLK_HZ=$(STM32_PCLK_HZ)

MODULES += arch/arm-m dev/uart/stm32_usart
SRCS += $(LOCAL_DIR)/platform.c
