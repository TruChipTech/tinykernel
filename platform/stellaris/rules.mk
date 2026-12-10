# TI/Luminary Stellaris LM3S Cortex-M3 microcontrollers
LOCAL_DIR := $(GET_LOCAL_DIR)

PLATFORM := stellaris
ARM_CPU := cortex-m3
ARM_M_NUM_IRQS := 48

ROMBASE := 0x00000000
MEMBASE := 0x20000000
# flash / RAM sizes come from the target (part specific)

MODULES += arch/arm-m dev/uart/pl011
SRCS += $(LOCAL_DIR)/platform.c
