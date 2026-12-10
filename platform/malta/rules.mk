# MIPS Malta evaluation board as emulated by QEMU (-M malta): GT-64120
# system controller, PIIX4 south bridge (i8259 PICs, i8254 PIT, 16550 uart)
LOCAL_DIR := $(GET_LOCAL_DIR)

PLATFORM := malta
MODULES += arch/mips dev/uart/ns16550

# kseg0: cached, unmapped view of physical 0.  The first megabyte is left to
# the boot loader (YAMON keeps its environment there).
MEMBASE := 0x80000000
MEMSIZE ?= 0x08000000
KERNEL_LOAD_OFFSET := 0x100000

SRCS += $(LOCAL_DIR)/platform.c
