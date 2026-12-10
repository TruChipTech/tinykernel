# RISC-V, RV32 and RV64, machine or supervisor mode
LOCAL_DIR := $(GET_LOCAL_DIR)

ARCH := riscv
INCLUDES += -I$(LOCAL_DIR)/include

# set by the target/project
RISCV_XLEN ?= 64
RISCV_MODE ?= machine

ifeq ($(TOOLCHAIN_PREFIX),)
TOOLCHAIN_PREFIX := $(firstword $(foreach p,riscv64-unknown-elf- riscv64-elf- riscv32-unknown-elf- riscv32-elf- riscv64-linux-gnu-,$(if $(shell which $(p)gcc 2>/dev/null),$(p))))
endif

# integer only: the kernel never touches F/D state, so none is switched
ifeq ($(RISCV_XLEN),32)
RISCV_MARCH ?= rv32imac_zicsr_zifencei
RISCV_MABI ?= ilp32
ARCH_LDFLAGS += -m elf32lriscv
else ifeq ($(RISCV_XLEN),64)
RISCV_MARCH ?= rv64imac_zicsr_zifencei
RISCV_MABI ?= lp64
ARCH_LDFLAGS += -m elf64lriscv
else
$(error RISCV_XLEN must be 32 or 64)
endif

ARCH_CFLAGS += -march=$(RISCV_MARCH) -mabi=$(RISCV_MABI) -mcmodel=medany -fno-omit-frame-pointer

ifeq ($(RISCV_MODE),supervisor)
DEFINES += RISCV_S_MODE=1
else ifeq ($(RISCV_MODE),machine)
DEFINES += RISCV_M_MODE=1
else
$(error RISCV_MODE must be machine or supervisor)
endif

SRCS += \
	$(LOCAL_DIR)/start.S \
	$(LOCAL_DIR)/asm.S \
	$(LOCAL_DIR)/arch.c \
	$(LOCAL_DIR)/exceptions.c \
	$(LOCAL_DIR)/time.c \
	$(LOCAL_DIR)/mp.c \
	$(LOCAL_DIR)/sbi.c
