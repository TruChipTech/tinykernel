# ARM Cortex-M (ARMv6-M, ARMv7-M, ARMv8-M mainline)
LOCAL_DIR := $(GET_LOCAL_DIR)

ARCH := arm-m
INCLUDES += -I$(LOCAL_DIR)/include

ifeq ($(TOOLCHAIN_PREFIX),)
TOOLCHAIN_PREFIX := arm-none-eabi-
endif

ifeq ($(ARM_CPU),)
$(error the target must set ARM_CPU (cortex-m0, cortex-m3, ...))
endif

# Soft float ABI: the kernel never touches the FPU, so there is no FP context
# to save and exception frames always have the basic 8 word layout.
ARCH_CFLAGS += -mthumb -mcpu=$(ARM_CPU) -mfloat-abi=soft

# number of external interrupt lines the vector table is built for
ARM_M_NUM_IRQS ?= 32
# stack used by the boot code and afterwards by the idle thread
ARM_M_BOOT_STACK_SIZE ?= 2048
DEFINES += ARM_M_NUM_IRQS=$(ARM_M_NUM_IRQS) ARM_M_BOOT_STACK_SIZE=$(ARM_M_BOOT_STACK_SIZE)

# SysTick as the kernel time base (platforms without one provide their own)
ARM_M_USE_SYSTICK ?= 1
SYSTICK_HZ ?= 1000
ifeq ($(ARM_M_USE_SYSTICK),1)
DEFINES += SYSTICK_HZ=$(SYSTICK_HZ)
SRCS += $(LOCAL_DIR)/systick.c
endif

# exit QEMU through ARM semihosting on poweroff (needs "-semihosting")
ARM_M_SEMIHOSTING ?= 0
ifeq ($(ARM_M_SEMIHOSTING),1)
DEFINES += ARM_M_SEMIHOSTING=1
endif

SRCS += \
	$(LOCAL_DIR)/asm.S \
	$(LOCAL_DIR)/arch.c \
	$(LOCAL_DIR)/nvic.c \
	$(LOCAL_DIR)/atomic.c \
	$(LOCAL_DIR)/halt.c
