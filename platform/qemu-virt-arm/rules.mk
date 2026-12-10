# QEMU "virt" machine, 32-bit (ARMv7-A) or 64-bit (ARMv8-A)
LOCAL_DIR := $(GET_LOCAL_DIR)

PLATFORM := qemu-virt-arm
ARCH ?= arm64
MODULES += arch/$(ARCH) \
	dev/interrupt/arm_gic \
	dev/timer/arm_generic \
	dev/uart/pl011 \
	dev/power/psci

# RAM starts at 1 GiB; QEMU places a device tree at the very start of RAM
# for ELF images, so the kernel is loaded a little higher.
MEMBASE := 0x40000000
MEMSIZE ?= 0x08000000
KERNEL_LOAD_OFFSET := 0x100000

INCLUDES += -I$(LOCAL_DIR)/include
SRCS += $(LOCAL_DIR)/platform.c
