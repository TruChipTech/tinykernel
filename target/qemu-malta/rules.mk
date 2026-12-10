# MIPS Malta board on QEMU, MIPS32r2 (24Kf), big endian
LOCAL_DIR := $(GET_LOCAL_DIR)

TARGET := qemu-malta
MIPS_ENDIAN := big
MODULES += platform/malta

QEMU := qemu-system-mips
QEMU_FLAGS := -machine malta -cpu 24Kf -m 128
