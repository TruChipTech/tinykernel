# BBC micro:bit v1: nRF51822 (Cortex-M0), 256 KiB flash, 16 KiB RAM.
# The usb serial port is wired to P0.24 (tx) / P0.25 (rx).
TARGET := microbit
ROMSIZE := 0x00040000
MEMSIZE := 0x00004000
ARM_M_BOOT_STACK_SIZE := 1024
ARM_M_SEMIHOSTING ?= 1
DEFINES += NRF51_UART_TX_PIN=24 NRF51_UART_RX_PIN=25 \
	DEFAULT_STACK_SIZE=1024 CONSOLE_HISTORY=2 CONSOLE_LINE_LEN=80
MODULES += platform/nrf51xxx

QEMU := qemu-system-arm
QEMU_FLAGS := -machine microbit -semihosting
