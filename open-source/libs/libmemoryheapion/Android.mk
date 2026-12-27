LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)

LOCAL_SRC_FILES := \
    MemoryHeapIon.cpp \

LOCAL_ADDITIONAL_DEPENDENCIES += \
	$(TARGET_OUT_INTERMEDIATES)/KERNEL_OBJ/usr

LOCAL_C_INCLUDES:= \
	$(TARGET_OUT_INTERMEDIATES)/KERNEL_OBJ/usr/include/video

LOCAL_SHARED_LIBRARIES :=       \
        libutils                \
        libcutils               \
	liblog

LOCAL_MODULE := libmemoryheapion
LOCAL_MODULE_TAGS := optional
LOCAL_C_INCLUDES += \
	$(TOP)/device/samsung/sharkls-common/include/video \
	$(TOP)/frameworks/av/media/ndk/include \
	$(TOP)/frameworks/native/libs/nativewindow/include
# J3X3G_SCRIPTLESS: vendor copy for camera.sc8830.so & hwcomposer.sc8830.so
LOCAL_POST_INSTALL_CMD := mkdir -p $(TARGET_OUT_VENDOR)/lib && cp -f $(TARGET_OUT_SHARED_LIBRARIES)/libmemoryheapion.so $(TARGET_OUT_VENDOR)/lib/libmemoryheapion.so
include $(BUILD_SHARED_LIBRARY)

