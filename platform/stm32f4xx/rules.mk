# STMicroelectronics STM32F4 (Cortex-M4)
PLATFORM := stm32f4xx
ARM_CPU := cortex-m4
ARM_M_NUM_IRQS ?= 82
DEFINES += STM32F4XX=1
MODULES += platform/stm32
