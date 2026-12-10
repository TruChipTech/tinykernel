# Digilent Zybo (Zynq-7010); runs on QEMU's xilinx-zynq-a9 machine
LOCAL_DIR := $(GET_LOCAL_DIR)

TARGET := zybo
MODULES += platform/zynq

QEMU := qemu-system-arm
# the board's console is uart 1
QEMU_FLAGS := -machine xilinx-zynq-a9 -m 256 -serial null -serial stdio -monitor none
