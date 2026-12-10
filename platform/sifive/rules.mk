# SiFive Freedom SoCs: FE310 ("e", HiFive1 / QEMU sifive_e) and FU540 ("u", HiFive Unleashed / QEMU sifive_u)
LOCAL_DIR := $(GET_LOCAL_DIR)

PLATFORM := sifive
MODULES += arch/riscv \
	dev/interrupt/riscv_plic \
	dev/uart/sifive

ifeq ($(SIFIVE_VARIANT),e)
DEFINES += SIFIVE_E=1
else ifeq ($(SIFIVE_VARIANT),u)
DEFINES += SIFIVE_U=1
else
$(error SIFIVE_VARIANT must be e or u)
endif

SRCS += $(LOCAL_DIR)/platform.c
