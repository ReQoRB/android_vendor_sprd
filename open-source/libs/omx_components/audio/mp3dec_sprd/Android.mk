LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)

LOCAL_SRC_FILES := \
 SPRDMP3Decoder.cpp

LOCAL_C_INCLUDES := \
 frameworks/av/media//include \
 frameworks/av/media//codecs/mp3dec_sprd \
 frameworks/av/include/media/stagefright \
 $(TOP)/vendor/sprd/open-source/libs/libstagefrighthw/include \
 $(TOP)/vendor/sprd/open-source/libs/libmemoryheapion \
 $(TOP)/vendor/sprd/open-source/libs/libstagefrighthw/include/openmax

LOCAL_CFLAGS := -DOSCL_EXPORT_REF= -DOSCL_IMPORT_REF=

LOCAL_LDFLAGS += -Wl,-z,notext -Wl,--no-fatal-warnings

LOCAL_SHARED_LIBRARIES := \
 libstagefright_omx libstagefright_foundation libstagefrighthw libutils libui libmemoryheapion libdl libcutils liblog 


LOCAL_MODULE := libstagefright_sprd_mp3dec
LOCAL_MODULE_TAGS := optional
LOCAL_32_BIT_ONLY := true

LOCAL_VENDOR_MODULE := true
LOCAL_HEADER_LIBRARIES += libstagefright_headers media_plugin_headers
LOCAL_C_INCLUDES += \
	$(TOP)/device/samsung/sharkls-common/include/video \
	$(TOP)/frameworks/av/media/ndk/include \
	$(TOP)/frameworks/native/libs/nativewindow/include
include $(BUILD_SHARED_LIBRARY)
