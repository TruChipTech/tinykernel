LOCAL_DIR := $(GET_LOCAL_DIR)
INCLUDES += -I$(LOCAL_DIR)/include
DEFINES += WITH_LIB_FS=1
MODULES += lib/bio
SRCS += $(LOCAL_DIR)/fs.c $(LOCAL_DIR)/memfs.c $(LOCAL_DIR)/fs_cmds.c
