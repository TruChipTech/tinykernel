# STM32VLDISCOVERY: STM32F100RB, 128 KiB flash and just 8 KiB of RAM.
# Everything is trimmed to fit: 1 KiB stacks, no shell history, and a vector
# table that stops after the console usart interrupt.
TARGET := stm32vldiscovery
ROMSIZE := 0x00020000
MEMSIZE := 0x00002000
STM32_SYSCLK_HZ := 24000000
ARM_M_NUM_IRQS := 38
ARM_M_BOOT_STACK_SIZE := 1024
ARM_M_SEMIHOSTING ?= 1
DEFINES += DEFAULT_STACK_SIZE=1024 CONSOLE_HISTORY=0 CONSOLE_LINE_LEN=80
MODULES += platform/stm32f1xx

QEMU := qemu-system-arm
QEMU_FLAGS := -machine stm32vldiscovery -semihosting
