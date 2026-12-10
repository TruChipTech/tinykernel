# IBM PC compatible (QEMU "pc"/i440fx, and real machines booted by a
# Multiboot loader such as GRUB)
LOCAL_DIR := $(GET_LOCAL_DIR)

PLATFORM := pc
MODULES += arch/x86 dev/uart/ns16550

# The image is linked at 1 MiB.  MEMSIZE only bounds the link; the heap is
# sized at boot from the Multiboot memory map.
MEMBASE := 0x0
MEMSIZE ?= 0x08000000
KERNEL_LOAD_OFFSET := 0x100000

# mirror console output to the VGA text screen
PC_VGA_CONSOLE ?= 1
DEFINES += PC_VGA_CONSOLE=$(PC_VGA_CONSOLE)

INCLUDES += -I$(LOCAL_DIR)/include
SRCS += \
	$(LOCAL_DIR)/platform.c \
	$(LOCAL_DIR)/interrupts.c \
	$(LOCAL_DIR)/timer.c \
	$(LOCAL_DIR)/vga.c

# Multiboot with the a.out address fields: boot the flat binary
QEMU_IMAGE := bin
