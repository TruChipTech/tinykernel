# ARM MPS2 with the AN385 FPGA image
TARGET := mps2-an385
MPS2_MACHINE := an385
MODULES += platform/mps2

QEMU := qemu-system-arm
QEMU_FLAGS := -machine mps2-an385 -semihosting
