# QEMU "virt" machine for m68k (Goldfish devices)
LOCAL_DIR := $(GET_LOCAL_DIR)

PLATFORM := qemu-virt-m68k
MODULES += arch/m68k \
	dev/interrupt/goldfish_pic \
	dev/timer/goldfish_rtc \
	dev/uart/goldfish_tty

# ram starts at 0; leave the first 64 KiB alone so stray null pointer writes
# do not land in the image
MEMBASE := 0x00000000
MEMSIZE ?= 0x08000000
KERNEL_LOAD_OFFSET := 0x10000

SRCS += $(LOCAL_DIR)/platform.c
