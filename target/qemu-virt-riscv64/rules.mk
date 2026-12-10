# QEMU virt, RV64 (set RISCV_MODE := supervisor in the project to run on OpenSBI)
LOCAL_DIR := $(GET_LOCAL_DIR)

TARGET := qemu-virt-riscv64
RISCV_XLEN := 64
RISCV_MODE ?= machine
SMP_MAX_CPUS ?= 4
MODULES += platform/qemu-virt-riscv

QEMU := qemu-system-riscv64
ifeq ($(RISCV_MODE),supervisor)
QEMU_FLAGS := -machine virt -bios default -smp $(SMP_MAX_CPUS) -m 128
else
QEMU_FLAGS := -machine virt -bios none -smp $(SMP_MAX_CPUS) -m 128
endif
