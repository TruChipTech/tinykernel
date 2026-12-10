LOCAL_DIR := $(GET_LOCAL_DIR)
MODULES += lib/unittest
SRCS += \
	$(LOCAL_DIR)/tests_main.c \
	$(LOCAL_DIR)/libc_tests.c \
	$(LOCAL_DIR)/heap_tests.c \
	$(LOCAL_DIR)/thread_tests.c \
	$(LOCAL_DIR)/sync_tests.c \
	$(LOCAL_DIR)/timer_tests.c \
	$(LOCAL_DIR)/smp_tests.c
