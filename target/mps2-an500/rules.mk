# ARM MPS2 with the AN500 FPGA image
TARGET := mps2-an500
MPS2_MACHINE := an500
MODULES += platform/mps2

QEMU := qemu-system-arm
QEMU_FLAGS := -machine mps2-an500 -semihosting
