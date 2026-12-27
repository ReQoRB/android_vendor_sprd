LOCAL_PATH:= $(call my-dir)
include $(CLEAR_VARS)

LOCAL_SRC_FILES := \
 SoftIMAADPCM.cpp

LOCAL_C_INCLUDES := \
 frameworks/av/media//include \
	$(TOP)/vendor/sprd/open-source/libs/libstagefrighthw/include/openmax

LOCAL_SHARED_LIBRARIES := \
 libstagefright_omx libstagefright_foundation libutils liblog

LOCAL_MODULE := libstagefright_soft_imaadpcmdec
LOCAL_MODULE_TAGS := optional

LOCAL_VENDOR_MODULE := true
LOCAL_HEADER_LIBRARIES += libstagefright_headers media_plugin_headers
LOCAL_C_INCLUDES += \
	$(TOP)/device/samsung/sharkls-common/include/video \
	$(TOP)/frameworks/av/media/ndk/include \
	$(TOP)/frameworks/native/libs/nativewindow/include
include $(BUILD_SHARED_LIBRARY)
