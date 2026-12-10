# Raspberry Pi 3 Model B (BCM2837, 4x Cortex-A53), 64-bit
LOCAL_DIR := $(GET_LOCAL_DIR)

TARGET := rpi3
ARCH := arm64
ARM64_CPU := cortex-a53
SMP_MAX_CPUS ?= 4
MODULES += platform/bcm28xx

QEMU := qemu-system-aarch64
QEMU_FLAGS := -machine raspi3b
