# PC, 32-bit protected mode
LOCAL_DIR := $(GET_LOCAL_DIR)

TARGET := pc-x86
SUBARCH := x86-32
SMP_MAX_CPUS := 1
MODULES += platform/pc

QEMU := qemu-system-i386
QEMU_FLAGS := -machine pc -cpu qemu32 -m 128 -no-reboot -device isa-debug-exit,iobase=0xf4,iosize=0x04
