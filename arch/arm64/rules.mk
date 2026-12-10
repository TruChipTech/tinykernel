LOCAL_DIR := $(GET_LOCAL_DIR)

ARCH := arm64
INCLUDES += -I$(LOCAL_DIR)/include

ifeq ($(TOOLCHAIN_PREFIX),)
TOOLCHAIN_PREFIX := $(firstword $(foreach p,aarch64-elf- aarch64-none-elf- aarch64-linux-gnu-,$(if $(shell which $(p)gcc 2>/dev/null),$(p))))
endif

ARM64_CPU ?= cortex-a53
# the kernel does not use FP/SIMD, so no FP state needs to be switched
ARCH_CFLAGS += -mcpu=$(ARM64_CPU) -mgeneral-regs-only -mstrict-align -fno-omit-frame-pointer -mno-outline-atomics
ARCH_LDFLAGS += -z max-page-size=4096

SRCS += \
	$(LOCAL_DIR)/start.S \
	$(LOCAL_DIR)/exceptions.S \
	$(LOCAL_DIR)/context.S \
	$(LOCAL_DIR)/arch.c
