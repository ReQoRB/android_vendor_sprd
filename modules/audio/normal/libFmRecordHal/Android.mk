
LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)

LOCAL_C_INCLUDES += \
	external/tinyalsa/include \
	frameworks/base/include

LOCAL_SHARED_LIBRARIES:= libcutils libutils libtinyalsa libaudioutils

LOCAL_MODULE_TAGS := optional

LOCAL_MODULE := libFMHalSource

LOCAL_SRC_FILES := FMHalSource.cpp RingBuffer.cpp tinyalsa_util.c
LOCAL_C_INCLUDES += vendor/sprd/modules/audio/normal

LOCAL_VENDOR_MODULE := true

# [A10-fix-liblog]
LOCAL_SHARED_LIBRARIES += liblog
include $(BUILD_SHARED_LIBRARY)

