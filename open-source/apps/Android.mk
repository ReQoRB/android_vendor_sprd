LOCAL_PATH := $(call my-dir)

# J3X3G_FAZ5_37: Build essential SC8830 CPW modem runtime daemons (already
# declared in sharkls.mk, init.sc8830.rc, cp_diskserver.rc, refnotify.rc,
# modem_control.rc, and sepolicy/file_contexts).
# Only include these 3 daemons because modemd and engpc are prebuilt.
include $(call all-named-subdir-makefiles,nvitem refnotify modem_control)
