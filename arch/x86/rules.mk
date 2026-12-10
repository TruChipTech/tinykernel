# x86: 32-bit protected mode (SUBARCH := x86-32) or 64-bit long mode (x86-64)
LOCAL_DIR := $(GET_LOCAL_DIR)

ARCH := x86
SUBARCH ?= x86-32
INCLUDES += -I$(LOCAL_DIR)/include

# the host compiler is a fine x86 cross compiler; override with TOOLCHAIN_PREFIX
ifeq ($(TOOLCHAIN_PREFIX),)
TOOLCHAIN_PREFIX := $(firstword $(foreach p,x86_64-elf- x86_64-linux-gnu-,$(if $(shell which $(p)gcc 2>/dev/null),$(p))))
endif

# the kernel uses no FP/SSE at all, so there is no FP state to switch
X86_COMMON_CFLAGS := -mgeneral-regs-only -fno-omit-frame-pointer -fcf-protection=none \
	-fno-stack-clash-protection

ifeq ($(SUBARCH),x86-64)
X86_CPU ?= x86-64
ARCH_CFLAGS += -m64 -march=$(X86_CPU) -mno-red-zone -mcmodel=small $(X86_COMMON_CFLAGS)
ARCH_LDFLAGS += -m elf_x86_64 -z max-page-size=4096
DEFINES += ARCH_X86_64=1
SRCS += $(LOCAL_DIR)/start64.S
else ifeq ($(SUBARCH),x86-32)
X86_CPU ?= i686
ARCH_CFLAGS += -m32 -march=$(X86_CPU) -mpreferred-stack-boundary=2 $(X86_COMMON_CFLAGS)
ARCH_LDFLAGS += -m elf_i386 -z max-page-size=4096
DEFINES += ARCH_X86_32=1
SRCS += $(LOCAL_DIR)/start32.S
else
$(error unknown x86 SUBARCH '$(SUBARCH)')
endif

ifneq ($(SMP_MAX_CPUS),)
ifneq ($(SMP_MAX_CPUS),1)
$(error the x86 port is uniprocessor only: SMP_MAX_CPUS must be 1)
endif
endif

SRCS += \
	$(LOCAL_DIR)/exceptions.S \
	$(LOCAL_DIR)/context.S \
	$(LOCAL_DIR)/arch.c \
	$(LOCAL_DIR)/descriptor.c \
	$(LOCAL_DIR)/mmu.c
