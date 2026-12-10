# STMicroelectronics STM32F2 (Cortex-M3)
PLATFORM := stm32f2xx
ARM_CPU := cortex-m3
ARM_M_NUM_IRQS ?= 81
DEFINES += STM32F2XX=1
MODULES += platform/stm32
