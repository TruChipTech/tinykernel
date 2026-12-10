LOCAL_DIR := $(GET_LOCAL_DIR)
INCLUDES += -I$(LOCAL_DIR)/include
SRCS += \
	$(LOCAL_DIR)/string.c \
	$(LOCAL_DIR)/printf.c \
	$(LOCAL_DIR)/stdlib.c \
	$(LOCAL_DIR)/ctype.c \
	$(LOCAL_DIR)/strerror.c
