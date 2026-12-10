LOCAL_DIR := $(GET_LOCAL_DIR)

SRCS += \
	$(LOCAL_DIR)/main.c \
	$(LOCAL_DIR)/init.c \
	$(LOCAL_DIR)/thread.c \
	$(LOCAL_DIR)/mutex.c \
	$(LOCAL_DIR)/semaphore.c \
	$(LOCAL_DIR)/event.c \
	$(LOCAL_DIR)/condvar.c \
	$(LOCAL_DIR)/msgqueue.c \
	$(LOCAL_DIR)/timer.c \
	$(LOCAL_DIR)/mp.c \
	$(LOCAL_DIR)/debug.c
