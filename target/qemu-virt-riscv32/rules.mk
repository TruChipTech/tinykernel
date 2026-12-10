# QEMU virt, RV32 (set RISCV_MODE := supervisor in the project to run on OpenSBI)
LOCAL_DIR := $(GET_LOCAL_DIR)

TARGET := qemu-virt-riscv32
RISCV_XLEN := 32
RISCV_MODE ?= machine
SMP_MAX_CPUS ?= 4
MODULES += platform/qemu-virt-riscv

QEMU := qemu-system-riscv32
ifeq ($(RISCV_MODE),supervisor)
# Many distributions ship only the 64-bit OpenSBI image with QEMU.  Point
# RISCV32_OPENSBI at an opensbi-riscv32-generic-fw_dynamic.bin if yours is
# somewhere else; without one the project still builds but can not be run.
RISCV32_OPENSBI ?= $(firstword $(wildcard \
	/usr/share/qemu/opensbi-riscv32-generic-fw_dynamic.bin \
	/usr/lib/riscv32-linux-gnu/opensbi/generic/fw_dynamic.bin \
	/usr/local/share/qemu/opensbi-riscv32-generic-fw_dynamic.bin \
	/usr/share/opensbi/ilp32/generic/firmware/fw_dynamic.bin))
ifeq ($(RISCV32_OPENSBI),)
$(warning no 32-bit OpenSBI firmware found, set RISCV32_OPENSBI=<path> to run $(TARGET) in supervisor mode)
QEMU :=
else
QEMU_FLAGS := -machine virt -bios $(RISCV32_OPENSBI) -smp $(SMP_MAX_CPUS) -m 128
endif
else
QEMU_FLAGS := -machine virt -bios none -smp $(SMP_MAX_CPUS) -m 128
endif
