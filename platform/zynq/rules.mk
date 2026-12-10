# Xilinx Zynq-7000 (Cortex-A9)
LOCAL_DIR := $(GET_LOCAL_DIR)

PLATFORM := zynq
ARCH := arm
ARM_CPU := cortex-a9
MODULES += arch/arm \
	dev/interrupt/arm_gic \
	dev/timer/arm_a9_gtimer \
	dev/uart/cadence

# DDR is mapped from 0; the first megabyte is left alone (on-chip memory
# and boot ROM remapping live there on real hardware)
MEMBASE := 0x00000000
MEMSIZE ?= 0x10000000
KERNEL_LOAD_OFFSET := 0x100000

# console uart (0 or 1) and the global timer input clock (CPU_3x2x).
# QEMU models the timer at a fixed 100 MHz; real boards typically run it
# at 333 MHz (zybo: 325 MHz).
ZYNQ_UART ?= 1
ZYNQ_GTIMER_HZ ?= 100000000
DEFINES += ZYNQ_UART=$(ZYNQ_UART) ZYNQ_GTIMER_HZ=$(ZYNQ_GTIMER_HZ)

INCLUDES += -I$(LOCAL_DIR)/include
SRCS += $(LOCAL_DIR)/platform.c
