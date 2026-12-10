# QEMU virt, AArch64
LOCAL_DIR := $(GET_LOCAL_DIR)

TARGET := qemu-virt-arm64
ARCH := arm64
SMP_MAX_CPUS ?= 4
MODULES += platform/qemu-virt-arm

QEMU := qemu-system-aarch64
QEMU_FLAGS := -machine virt -cpu cortex-a53 -smp $(SMP_MAX_CPUS) -m 128
