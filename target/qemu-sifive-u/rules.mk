# SiFive Freedom U540 (HiFive Unleashed), as emulated by QEMU's sifive_u machine:
# RV64, 1 E51 + 4 U54 harts, kernel in machine mode straight out of reset.
LOCAL_DIR := $(GET_LOCAL_DIR)

TARGET := qemu-sifive-u
RISCV_XLEN := 64
RISCV_MODE := machine
SMP_MAX_CPUS ?= 5
SIFIVE_VARIANT := u
MODULES += platform/sifive

MEMBASE := 0x80000000
MEMSIZE ?= 0x08000000

QEMU := qemu-system-riscv64
# the machine needs at least 2 harts (E51 + one U54)
QEMU_FLAGS := -machine sifive_u -bios none -smp $(if $(filter 1,$(SMP_MAX_CPUS)),2,$(SMP_MAX_CPUS)) -m 128
