# ARM MPS2 / MPS3 FPGA prototyping boards (Cortex-M "application note" images).
# The target selects the image with MPS2_MACHINE.
LOCAL_DIR := $(GET_LOCAL_DIR)

PLATFORM := mps2

# Memory maps as modelled by QEMU (hw/arm/mps2.c, hw/arm/mps2-tz.c).
ifeq ($(MPS2_MACHINE),an385)
# Cortex-M3: 4 MiB SSRAM1 at 0 (code), 4 MiB SSRAM2/3 at 0x20000000
ARM_CPU := cortex-m3
ROMBASE := 0x00000000
MEMBASE := 0x20000000
MPS2_UART0_BASE := 0x40004000
MPS2_UART0_RX_IRQ := 0
MPS2_SYSCLK_HZ := 25000000
MPS2_PCLK_HZ := 25000000
ARM_M_NUM_IRQS := 32
else ifeq ($(MPS2_MACHINE),an386)
ARM_CPU := cortex-m4
ROMBASE := 0x00000000
MEMBASE := 0x20000000
MPS2_UART0_BASE := 0x40004000
MPS2_UART0_RX_IRQ := 0
MPS2_SYSCLK_HZ := 25000000
MPS2_PCLK_HZ := 25000000
ARM_M_NUM_IRQS := 32
else ifeq ($(MPS2_MACHINE),an500)
ARM_CPU := cortex-m7
ROMBASE := 0x00000000
MEMBASE := 0x20000000
MPS2_UART0_BASE := 0x40004000
MPS2_UART0_RX_IRQ := 0
MPS2_SYSCLK_HZ := 25000000
MPS2_PCLK_HZ := 25000000
ARM_M_NUM_IRQS := 32
else ifeq ($(MPS2_MACHINE),an505)
# Cortex-M33 (ARMv8-M) IoTKit.  The cpu boots in the secure state with VTOR
# at 0x10000000, the secure alias of the SSRAM at 0, so the image is linked
# there; data lives in the 4 MiB of SSRAM2/3 (secure alias 0x38000000).
# With the SAU left disabled the whole address space is secure, so the
# peripherals answer at their secure alias (+0x10000000).
ARM_CPU := cortex-m33
ROMBASE := 0x10000000
MEMBASE := 0x38000000
MPS2_UART0_BASE := 0x50200000
# The combined uart0 interrupt is used: QEMU (8.2) has the separate rx (32)
# and tx (33) lines of the TrustZone boards the other way round than the
# FPGA image, the combined line is right on both.
MPS2_UART0_RX_IRQ := 42
MPS2_SYSCLK_HZ := 20000000
MPS2_PCLK_HZ := 20000000
ARM_M_NUM_IRQS := 96
else ifeq ($(MPS2_MACHINE),an547)
# MPS3, Cortex-M55 SSE-300: 512 KiB ITCM at 0 (secure alias 0x10000000) for
# code, 2 MiB internal SRAM (secure alias 0x31000000) for data.
ARM_CPU := cortex-m55
ROMBASE := 0x10000000
ROMSIZE := 0x00080000
MEMBASE := 0x31000000
MEMSIZE ?= 0x00200000
MPS2_UART0_BASE := 0x59303000
# combined uart0 interrupt, see the an505 note above
MPS2_UART0_RX_IRQ := 43
MPS2_SYSCLK_HZ := 32000000
MPS2_PCLK_HZ := 25000000
ARM_M_NUM_IRQS := 96
else
$(error MPS2_MACHINE must be one of an385 an386 an500 an505 an547)
endif

ROMSIZE ?= 0x00400000
MEMSIZE ?= 0x00400000

# QEMU exits through semihosting when the kernel powers off
ARM_M_SEMIHOSTING ?= 1

DEFINES += \
	MPS2_UART0_BASE=$(MPS2_UART0_BASE) \
	MPS2_UART0_RX_IRQ=$(MPS2_UART0_RX_IRQ) \
	MPS2_SYSCLK_HZ=$(MPS2_SYSCLK_HZ) \
	MPS2_PCLK_HZ=$(MPS2_PCLK_HZ)

MODULES += arch/arm-m dev/uart/cmsdk
SRCS += $(LOCAL_DIR)/platform.c
