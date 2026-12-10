# Stellaris LM3S6965 evaluation board: Cortex-M3, 256 KiB flash, 64 KiB RAM
TARGET := lm3s6965evb
ROMSIZE := 0x00040000
MEMSIZE := 0x00010000
ARM_M_SEMIHOSTING ?= 1
MODULES += platform/stellaris

QEMU := qemu-system-arm
QEMU_FLAGS := -machine lm3s6965evb -semihosting
