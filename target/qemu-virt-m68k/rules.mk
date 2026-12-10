# QEMU virt, Motorola 68040
LOCAL_DIR := $(GET_LOCAL_DIR)

TARGET := qemu-virt-m68k
M68K_CPU := 68040
MODULES += platform/qemu-virt-m68k

QEMU := qemu-system-m68k
QEMU_FLAGS := -machine virt -cpu m68040 -m 128
