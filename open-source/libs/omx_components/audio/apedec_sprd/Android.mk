ifeq (0,true)
LOCAL_PATH:= $(call my-dir)

################################################################################

include $(CLEAR_VARS)

LOCAL_SRC_FILES := \
 SPRDAPEDecoder.cpp

LOCAL_C_INCLUDES := \
 frameworks/av/media//include \
 frameworks/av/include/media/stagefright \
 $(TOP)/vendor/sprd/open-source/libs/libstagefrighthw/include \
 $(TOP)/vendor/sprd/open-source/libs/libstagefrighthw/include/openmax \
 $(TOP)/vendor/sprd/open-source/libs/omx_components/audio/apedec_sprd/decode_inc

LOCAL_CFLAGS := -DOSCL_EXPORT_REF= -DOSCL_IMPORT_REF= -D_AACARM_ -D_ARMNINEPLATFORM_ -DAAC_DEC_LITTLE_ENDIAN

LOCAL_SHARED_LIBRARIES := \
 libstagefright_omx libstagefright_foundation libstagefrighthw libutils libui libmemoryheapion libdl libcutils

LOCAL_MODULE := libstagefright_sprd_apedec
LOCAL_MODULE_TAGS := optional

LOCAL_VENDOR_MODULE := true
LOCAL_HEADER_LIBRARIES += libstagefright_headers media_plugin_headers
LOCAL_C_INCLUDES += \
	$(TOP)/device/samsung/sharkls-common/include/video \
	$(TOP)/frameworks/av/media/ndk/include \
	$(TOP)/frameworks/native/libs/nativewindow/include
LOCAL_SHARED_LIBRARIES += liblog
include $(BUILD_SHARED_LIBRARY)
endif
################################################################################
