# MIPS Malta board on QEMU, MIPS32r2 (24Kf), little endian
LOCAL_DIR := $(GET_LOCAL_DIR)

TARGET := qemu-malta-el
MIPS_ENDIAN := little
MODULES += platform/malta

QEMU := qemu-system-mipsel
QEMU_FLAGS := -machine malta -cpu 24Kf -m 128
