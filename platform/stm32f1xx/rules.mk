# STMicroelectronics STM32F1 (Cortex-M3)
PLATFORM := stm32f1xx
ARM_CPU := cortex-m3
ARM_M_NUM_IRQS ?= 60
DEFINES += STM32F1XX=1
MODULES += platform/stm32
