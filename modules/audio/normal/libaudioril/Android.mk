LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)

LOCAL_SRC_FILES := \
    libaudioril.cpp

LOCAL_SHARED_LIBRARIES := \
    libutils \
    libcutils \
    liblog

ifeq ($(strip $(BOARD_SPRD_USE_SECRIL_AT)),true)
LOCAL_CFLAGS += -DSPRD_USE_SECRIL_AT
LOCAL_SHARED_LIBRARIES += libdl
else
LOCAL_C_INCLUDES := $(LOCAL_PATH)/include
endif

LOCAL_MODULE := libaudioril
LOCAL_MODULE_TAGS := optional
LOCAL_C_INCLUDES += vendor/sprd/modules/audio/normal

include $(BUILD_STATIC_LIBRARY)

#####################################
ifneq ($(strip $(BOARD_SPRD_USE_SECRIL_AT)),true)
include $(CLEAR_VARS)

LOCAL_EXPORT_C_INCLUDES := $(LOCAL_PATH)/include

LOCAL_MODULE := libaudio-ril
LOCAL_SRC_FILES := libaudio-ril.so
LOCAL_MODULE_TAGS := optional
LOCAL_MODULE_SUFFIX := .so
LOCAL_MODULE_CLASS := SHARED_LIBRARIES
LOCAL_C_INCLUDES += vendor/sprd/modules/audio/normal

LOCAL_VENDOR_MODULE := true
include $(BUILD_PREBUILT)
endif
