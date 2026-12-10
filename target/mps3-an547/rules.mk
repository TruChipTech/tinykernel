# ARM MPS3 with the AN547 FPGA image (Cortex-M55)
TARGET := mps3-an547
MPS2_MACHINE := an547
MODULES += platform/mps2

QEMU := qemu-system-arm
QEMU_FLAGS := -machine mps3-an547 -semihosting
