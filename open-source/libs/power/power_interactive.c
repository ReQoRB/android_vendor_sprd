/*
 * Copyright (C) 2012 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <dirent.h>
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <linux/time.h>
#include <stdbool.h>
#include <pthread.h>

#define LOG_TAG "InterHotplugPowerHAL"
#include <utils/Log.h>

#include <hardware/hardware.h>
#include <hardware/power.h>

/* J3X3G_FAZ5_13_POWERHAL: screen-on 2-core floor + launch boost + safe screen-off release */
#define BOOSTPULSE_PATH "/sys/devices/system/cpu/cpufreq/interactive/boostpulse"
#define CPU_BOOST_PATH "/sys/devices/system/cpu/cpufreq/interactive/boost"
#define CPU_IO_IS_BUSY_PATH "/sys/devices/system/cpu/cpufreq/interactive/io_is_busy"
#define CPU_MIN_CORES_PATH "/sys/devices/system/cpu/cpuhotplug/cpu_num_min_limit"
#define CPU_IO_IS_BUSY "1"

struct interhotplug_power_module {
    struct power_module base;
    pthread_mutex_t lock;
    int boostpulse_fd;
    int boostpulse_warned;
    const char *touchscreen_power_path;
};

static bool screen_on = true;
static bool launch_boost_active = false;

static void sysfs_write_quiet(const char *path, const char *s)
{
    int fd = open(path, O_WRONLY);
    if (fd < 0) {
        return;
    }
    if (write(fd, s, strlen(s)) < 0) {
        /* ignore transient early-boot permission errors */
    }
    close(fd);
}

static int boostpulse_open_locked(struct interhotplug_power_module *pm)
{
    char buf[80];

    if (pm->boostpulse_fd < 0) {
        pm->boostpulse_fd = open(BOOSTPULSE_PATH, O_WRONLY);

        if (pm->boostpulse_fd < 0) {
            if (!pm->boostpulse_warned) {
                strerror_r(errno, buf, sizeof(buf));
                ALOGE("Error opening %s: %s\n", BOOSTPULSE_PATH, buf);
                pm->boostpulse_warned = 1;
            }
        }
    }

    return pm->boostpulse_fd;
}

static void trigger_boostpulse_locked(struct interhotplug_power_module *pm)
{
    char buf[80];
    int len;

    if (boostpulse_open_locked(pm) >= 0) {
        len = write(pm->boostpulse_fd, "1", 1);
        if (len < 0) {
            strerror_r(errno, buf, sizeof(buf));
            ALOGE("Error writing to %s: %s\n", BOOSTPULSE_PATH, buf);
        }
    }
}

static void power_init(struct power_module __unused *module)
{
    sysfs_write_quiet(CPU_IO_IS_BUSY_PATH, CPU_IO_IS_BUSY);
}

static void power_set_interactive(struct power_module *module, int on)
{
    struct interhotplug_power_module *pm = (struct interhotplug_power_module *) module;

    pthread_mutex_lock(&pm->lock);
    screen_on = (on != 0);
    if (screen_on) {
        sysfs_write_quiet(CPU_MIN_CORES_PATH, launch_boost_active ? "4" : "2");
        trigger_boostpulse_locked(pm);
    } else {
        launch_boost_active = false;
        sysfs_write_quiet(CPU_BOOST_PATH, "0");
        sysfs_write_quiet(CPU_MIN_CORES_PATH, "1");
    }
    pthread_mutex_unlock(&pm->lock);
}

static void interhotplug_power_hint(struct power_module *module, power_hint_t hint,
                                    void *data)
{
    struct interhotplug_power_module *pm = (struct interhotplug_power_module *) module;

    switch (hint) {
    case POWER_HINT_INTERACTION:
        pthread_mutex_lock(&pm->lock);
        if (screen_on) {
            trigger_boostpulse_locked(pm);
        }
        pthread_mutex_unlock(&pm->lock);
        break;

    case POWER_HINT_LAUNCH: {
        bool enable = (data != NULL && (*(int32_t *)data) != 0);
        pthread_mutex_lock(&pm->lock);
        if (enable && screen_on) {
            launch_boost_active = true;
            sysfs_write_quiet(CPU_MIN_CORES_PATH, "4");
            sysfs_write_quiet(CPU_BOOST_PATH, "1");
        } else {
            launch_boost_active = false;
            sysfs_write_quiet(CPU_BOOST_PATH, "0");
            sysfs_write_quiet(CPU_MIN_CORES_PATH, screen_on ? "2" : "1");
        }
        pthread_mutex_unlock(&pm->lock);
        break;
    }

    case POWER_HINT_VSYNC:
        break;

    case POWER_HINT_LOW_POWER:
        break;

    default:
        break;
    }
}

static struct hw_module_methods_t power_module_methods = {
    .open = NULL,
};

struct interhotplug_power_module HAL_MODULE_INFO_SYM = {
    base: {
        common: {
            tag: HARDWARE_MODULE_TAG,
            module_api_version: POWER_MODULE_API_VERSION_0_2,
            hal_api_version: HARDWARE_HAL_API_VERSION,
            id: POWER_HARDWARE_MODULE_ID,
            name: "InterHotplug Power HAL",
            author: "The Android Open Source Project",
            methods: &power_module_methods,
        },

        init: power_init,
        setInteractive: power_set_interactive,
        powerHint: interhotplug_power_hint,
    },

    lock: PTHREAD_MUTEX_INITIALIZER,
    boostpulse_fd: -1,
    boostpulse_warned: 0,
};
