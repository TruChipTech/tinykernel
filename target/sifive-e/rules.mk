# SiFive Freedom E310 (HiFive1), as emulated by QEMU's sifive_e machine:
# RV32IMAC, code runs in place from flash, 16 KiB of RAM.
LOCAL_DIR := $(GET_LOCAL_DIR)

TARGET := sifive-e
RISCV_XLEN := 32
RISCV_MODE := machine
SMP_MAX_CPUS := 1
SIFIVE_VARIANT := e
MODULES += platform/sifive

ROMBASE := 0x20400000
ROMSIZE := 0x00400000
MEMBASE := 0x80000000
MEMSIZE := 0x00004000

# everything is sized for 16 KiB
DEFINES += \
	DEFAULT_STACK_SIZE=2048 \
	RISCV_BOOT_STACK_SIZE=1024 \
	PLIC_MAX_INT=53 \
	CONSOLE_HISTORY=0 \
	CONSOLE_LINE_LEN=80 \
	CONSOLE_RX_BUF_SIZE=16

QEMU := qemu-system-riscv32
QEMU_FLAGS := -machine sifive_e
