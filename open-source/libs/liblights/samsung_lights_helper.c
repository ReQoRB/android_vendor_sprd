/* Auto-generated Android 10 bringup helper for Samsung SC8830 / j3x3g liblights */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int write_sysfs_int(const char *path, int value) {
    int fd = open(path, O_WRONLY);
    if (fd < 0) {
        return -errno;
    }
    char buf[32];
    int len = snprintf(buf, sizeof(buf), "%d\n", value);
    ssize_t written = write(fd, buf, (size_t)len);
    int err = (written < 0) ? -errno : 0;
    close(fd);
    return err;
}

static int read_sysfs_int(const char *path, int *out_val) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        return -errno;
    }
    char buf[32];
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    if (n <= 0) {
        return -EIO;
    }
    buf[n] = '\0';
    *out_val = atoi(buf);
    return 0;
}

int get_max_panel_brightness(void) {
    static const char *paths[] = {
        "/sys/class/backlight/panel/max_brightness",
        "/sys/class/backlight/sprd_backlight/max_brightness",
        NULL
    };
    int val = 255;
    for (int i = 0; paths[i] != NULL; ++i) {
        if (read_sysfs_int(paths[i], &val) == 0 && val > 0) {
            return val;
        }
    }
    return 255;
}

int set_cur_panel_brightness(int brightness) {
    static const char *paths[] = {
        "/sys/class/backlight/panel/brightness",
        "/sys/class/backlight/sprd_backlight/brightness",
        NULL
    };
    int rc = -ENOENT;
    for (int i = 0; paths[i] != NULL; ++i) {
        rc = write_sysfs_int(paths[i], brightness);
        if (rc == 0) {
            return 0;
        }
    }
    return rc;
}

int set_cur_button_brightness(int brightness) {
    static const char *paths[] = {
        "/sys/class/sec/sec_touchkey/brightness",
        "/sys/class/leds/button-backlight/brightness",
        NULL
    };
    int rc = -ENOENT;
    for (int i = 0; paths[i] != NULL; ++i) {
        rc = write_sysfs_int(paths[i], brightness);
        if (rc == 0) {
            return 0;
        }
    }
    return rc;
}
