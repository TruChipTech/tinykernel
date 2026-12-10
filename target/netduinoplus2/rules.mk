# Netduino Plus 2: STM32F405RG, 1 MiB flash, 128 KiB SRAM
TARGET := netduinoplus2
ROMSIZE := 0x00100000
MEMSIZE := 0x00020000
# QEMU models the part at its full speed, 168 MHz
STM32_SYSCLK_HZ := 168000000
ARM_M_SEMIHOSTING ?= 1
MODULES += platform/stm32f4xx

QEMU := qemu-system-arm
QEMU_FLAGS := -machine netduinoplus2 -semihosting
