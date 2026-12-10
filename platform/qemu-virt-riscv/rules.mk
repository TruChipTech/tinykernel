# QEMU "virt" machine, RV32 or RV64, machine or supervisor mode
LOCAL_DIR := $(GET_LOCAL_DIR)

PLATFORM := qemu-virt-riscv
RISCV_MODE ?= machine
MODULES += arch/riscv \
	dev/interrupt/riscv_plic \
	dev/uart/ns16550

MEMBASE := 0x80000000
MEMSIZE ?= 0x08000000
ifeq ($(RISCV_MODE),supervisor)
# the first 2 MiB belong to the SBI firmware
KERNEL_LOAD_OFFSET := 0x200000
endif

SRCS += $(LOCAL_DIR)/platform.c
