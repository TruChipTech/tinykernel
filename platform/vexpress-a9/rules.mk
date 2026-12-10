# ARM Versatile Express with the Cortex-A9 MPCore daughterboard (CoreTile A9x4)
LOCAL_DIR := $(GET_LOCAL_DIR)

PLATFORM := vexpress-a9
ARCH := arm
ARM_CPU := cortex-a9
MODULES += arch/arm \
	dev/interrupt/arm_gic \
	dev/timer/arm_a9_gtimer \
	dev/uart/pl011

MEMBASE := 0x60000000
MEMSIZE ?= 0x08000000
KERNEL_LOAD_OFFSET := 0x10000

# input clock of the MPCore global timer; QEMU models it at 100 MHz
VEXPRESS_GTIMER_HZ ?= 100000000
DEFINES += VEXPRESS_GTIMER_HZ=$(VEXPRESS_GTIMER_HZ)

INCLUDES += -I$(LOCAL_DIR)/include
SRCS += $(LOCAL_DIR)/platform.c
