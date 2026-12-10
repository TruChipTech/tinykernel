# ARM Versatile Express, Cortex-A9 x4
LOCAL_DIR := $(GET_LOCAL_DIR)

TARGET := vexpress-a9
SMP_MAX_CPUS ?= 4
MODULES += platform/vexpress-a9

QEMU := qemu-system-arm
QEMU_FLAGS := -machine vexpress-a9 -smp $(SMP_MAX_CPUS) -m 128
