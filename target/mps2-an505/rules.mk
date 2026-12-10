# ARM MPS2 with the AN505 FPGA image
TARGET := mps2-an505
MPS2_MACHINE := an505
MODULES += platform/mps2

QEMU := qemu-system-arm
QEMU_FLAGS := -machine mps2-an505 -semihosting
