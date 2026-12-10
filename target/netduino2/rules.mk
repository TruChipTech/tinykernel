# Netduino 2: STM32F205RF, 1 MiB flash, 128 KiB SRAM
TARGET := netduino2
ROMSIZE := 0x00100000
MEMSIZE := 0x00020000
STM32_SYSCLK_HZ := 120000000
ARM_M_SEMIHOSTING ?= 1
MODULES += platform/stm32f2xx

QEMU := qemu-system-arm
QEMU_FLAGS := -machine netduino2 -semihosting
