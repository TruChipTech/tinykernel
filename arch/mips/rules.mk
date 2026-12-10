# MIPS32 release 2, big or little endian, kernel mode only (kseg0, no TLB use)
LOCAL_DIR := $(GET_LOCAL_DIR)

ARCH := mips
INCLUDES += -I$(LOCAL_DIR)/include

# set by the target/project
MIPS_ENDIAN ?= big
MIPS_MARCH ?= mips32r2

ifeq ($(SMP_MAX_CPUS),)
else ifneq ($(SMP_MAX_CPUS),1)
$(error the MIPS port is uniprocessor only: SMP_MAX_CPUS must be 1)
endif

# A bare metal compiler is preferred, but the Linux ones work as well: the
# kernel is built freestanding, non-PIC and without the compiler's libgcc
# (which is PIC "abicalls" code in the Linux toolchains; see libgcc.c).
# All of them can generate either byte order.
ifeq ($(TOOLCHAIN_PREFIX),)
TOOLCHAIN_PREFIX := $(firstword $(foreach p,mips-elf- mips-unknown-elf- mips-linux-gnu- mipsel-linux-gnu- mips64-linux-gnuabi64-,$(if $(shell which $(p)gcc 2>/dev/null),$(p))))
endif

ifeq ($(MIPS_ENDIAN),big)
MIPS_EFLAG := -EB
else ifeq ($(MIPS_ENDIAN),little)
MIPS_EFLAG := -EL
else
$(error MIPS_ENDIAN must be big or little)
endif

# soft float: the kernel never touches the FPU, so no FP state is switched.
# -G0: no gp relative data, gp is simply unused.
ARCH_CFLAGS += $(MIPS_EFLAG) -march=$(MIPS_MARCH) -mabi=32 -mno-abicalls -G0 -msoft-float \
	-mno-check-zero-division
ARCH_LDFLAGS += $(MIPS_EFLAG)

SRCS += \
	$(LOCAL_DIR)/start.S \
	$(LOCAL_DIR)/asm.S \
	$(LOCAL_DIR)/arch.c \
	$(LOCAL_DIR)/exceptions.c \
	$(LOCAL_DIR)/timer.c \
	$(LOCAL_DIR)/libgcc.c
