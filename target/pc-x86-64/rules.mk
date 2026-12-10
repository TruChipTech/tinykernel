# PC, 64-bit long mode
LOCAL_DIR := $(GET_LOCAL_DIR)

TARGET := pc-x86-64
SUBARCH := x86-64
SMP_MAX_CPUS := 1
MODULES += platform/pc

QEMU := qemu-system-x86_64
QEMU_FLAGS := -machine pc -cpu qemu64 -m 128 -no-reboot -device isa-debug-exit,iobase=0xf4,iosize=0x04
