# QEMU virt, ARMv7-A (Cortex-A15)
LOCAL_DIR := $(GET_LOCAL_DIR)

TARGET := qemu-virt-arm32
ARCH := arm
ARM_CPU := cortex-a15
SMP_MAX_CPUS ?= 4
MODULES += platform/qemu-virt-arm

QEMU := qemu-system-arm
QEMU_FLAGS := -machine virt -cpu cortex-a15 -smp $(SMP_MAX_CPUS) -m 128
