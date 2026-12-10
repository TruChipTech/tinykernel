# Raspberry Pi 2 Model B (BCM2836, 4x Cortex-A7), 32-bit
LOCAL_DIR := $(GET_LOCAL_DIR)

TARGET := rpi2
ARCH := arm
ARM_CPU := cortex-a7
SMP_MAX_CPUS ?= 4
MODULES += platform/bcm28xx

QEMU := qemu-system-arm
QEMU_FLAGS := -machine raspi2b
