# ARMv7-A (32-bit A-profile)
LOCAL_DIR := $(GET_LOCAL_DIR)

ARCH := arm
INCLUDES += -I$(LOCAL_DIR)/include

ifeq ($(TOOLCHAIN_PREFIX),)
TOOLCHAIN_PREFIX := $(firstword $(foreach p,arm-none-eabi- arm-eabi- arm-elf-,$(if $(shell which $(p)gcc 2>/dev/null),$(p))))
endif

ARM_CPU ?= cortex-a15
# ARM state, no FP/NEON in the kernel (so no FP state needs to be switched)
ARCH_CFLAGS += -mcpu=$(ARM_CPU) -marm -mfloat-abi=soft -mno-unaligned-access -fno-omit-frame-pointer
ARCH_LDFLAGS += -z max-page-size=4096

SRCS += \
	$(LOCAL_DIR)/start.S \
	$(LOCAL_DIR)/exceptions.S \
	$(LOCAL_DIR)/context.S \
	$(LOCAL_DIR)/arch.c
