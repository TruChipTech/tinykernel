# Broadcom BCM2836/BCM2837 (Raspberry Pi 2 and 3), 32-bit or 64-bit
LOCAL_DIR := $(GET_LOCAL_DIR)

PLATFORM := bcm28xx
ARCH ?= arm
MODULES += arch/$(ARCH) \
	dev/timer/arm_generic \
	dev/uart/pl011

# RAM starts at 0; the firmware (and QEMU) load kernels at 0x8000 / 0x80000
MEMBASE := 0x00000000
MEMSIZE ?= 0x08000000
ifeq ($(ARCH),arm64)
KERNEL_LOAD_OFFSET := 0x80000
else
KERNEL_LOAD_OFFSET := 0x8000
endif

INCLUDES += -I$(LOCAL_DIR)/include
SRCS += \
	$(LOCAL_DIR)/platform.c \
	$(LOCAL_DIR)/intc.c
