# Motorola 68k (68020 and later; tested as a 68040), uniprocessor
LOCAL_DIR := $(GET_LOCAL_DIR)

ARCH := m68k
INCLUDES += -I$(LOCAL_DIR)/include

M68K_CPU ?= 68040

ifeq ($(TOOLCHAIN_PREFIX),)
TOOLCHAIN_PREFIX := $(firstword $(foreach p,m68k-elf- m68k-linux-gnu-,$(if $(shell which $(p)gcc 2>/dev/null),$(p))))
endif

# -msoft-float: the kernel never touches the FPU, so no FP state is switched.
# -malign-int:  give 32/64-bit types their natural 4 byte alignment instead of
#               the historical 2, which keeps pointers to them 4-aligned.
ARCH_CFLAGS += -mcpu=$(M68K_CPU) -msoft-float -malign-int -fno-omit-frame-pointer
ARCH_LDFLAGS += -m m68kelf

SRCS += \
	$(LOCAL_DIR)/start.S \
	$(LOCAL_DIR)/asm.S \
	$(LOCAL_DIR)/arch.c \
	$(LOCAL_DIR)/exceptions.c
