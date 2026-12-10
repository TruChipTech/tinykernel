# ARM MPS2 with the AN386 FPGA image
TARGET := mps2-an386
MPS2_MACHINE := an386
MODULES += platform/mps2

QEMU := qemu-system-arm
QEMU_FLAGS := -machine mps2-an386 -semihosting
