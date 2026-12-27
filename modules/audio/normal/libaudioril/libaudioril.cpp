#define LOG_TAG "wrap_AudioRil"

#include <unistd.h>
#include <errno.h>
#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <pthread.h>
#include <poll.h>
#include <arpa/inet.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <utils/Log.h>
#include <utils/String8.h>

#ifdef SPRD_USE_SECRIL_AT
#include <system/audio.h>
#else
#include <libaudio-ril.h>
#endif

#include "libaudioril.h"

#ifdef SPRD_USE_SECRIL_AT
/*
 * J3X3G_FAZ5_42: Direct native SC8830 3G WCDMA AT bridge over RILD @Multiclient abstract socket.
 * Replaces dlopen("libsecril-client.so") which is unavailable in Android 10 vendor namespace
 * (libsecril-client.so depended on system-only libbinder.so and was not installed in /vendor/lib).
 *
 * Wire format matches stock libsecril-client.cpp SendOemRequestHookRaw() & libreference-ril_sp.so:
 *   4-byte big-endian length prefix: htonl(12 + padded_len)
 *   Parcel body (ARM32 little-endian, 4-byte aligned):
 *     int32_t req_id = 59 (RIL_REQUEST_OEM_HOOK_RAW)
 *     int32_t token  = monotonic non-zero token
 *     int32_t len    = raw payload length (atLen + 3)
 *     uint8_t payload[padded_len]: buf[0]=0x30 ('0'), buf[1]=0x00, buf[2..atLen+1]=atCmd, buf[atLen+2]=0x00
 */
#define RIL_REQUEST_OEM_HOOK_RAW_ID 59

struct MulticlientAtBridge {
    int fd;
    int32_t token;
};

static pthread_mutex_t g_at_lock = PTHREAD_MUTEX_INITIALIZER;
static MulticlientAtBridge g_bridge = { -1, 1 };

static int connect_abstract_socket(const char* name) {
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        return -1;
    }

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    size_t name_len = strlen(name);
    if (name_len + 1 >= sizeof(addr.sun_path)) {
        close(fd);
        return -1;
    }
    addr.sun_path[0] = '\0';
    memcpy(addr.sun_path + 1, name, name_len);
    socklen_t addr_len = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + name_len);

    if (connect(fd, (struct sockaddr*)&addr, addr_len) < 0) {
        int saved_errno = errno;
        close(fd);
        errno = saved_errno;
        return -1;
    }
    return fd;
}

static void drain_socket_nonblock(int fd, int timeout_ms) {
    if (fd < 0) return;
    struct pollfd pfd;
    pfd.fd = fd;
    pfd.events = POLLIN;
    char tmp[512];
    int rounds = 0;
    while (rounds < 4 && poll(&pfd, 1, timeout_ms) > 0) {
        if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) {
            break;
        }
        if (pfd.revents & POLLIN) {
            ssize_t r = recv(fd, tmp, sizeof(tmp), MSG_DONTWAIT);
            if (r <= 0) break;
            timeout_ms = 0;
            rounds++;
        } else {
            break;
        }
    }
}

static int ensure_connected_locked(MulticlientAtBridge* b) {
    if (!b) return -1;
    if (b->fd >= 0) {
        drain_socket_nonblock(b->fd, 0);
        struct pollfd pfd;
        pfd.fd = b->fd;
        pfd.events = POLLERR | POLLHUP;
        if (poll(&pfd, 1, 0) > 0 && (pfd.revents & (POLLERR | POLLHUP | POLLNVAL))) {
            close(b->fd);
            b->fd = -1;
        }
    }
    if (b->fd < 0) {
        b->fd = connect_abstract_socket("Multiclient");
        if (b->fd < 0) {
            ALOGW("SPRD 3G AT: connect(@Multiclient) failed (%s), trying @Multiclient2", strerror(errno));
            b->fd = connect_abstract_socket("Multiclient2");
        }
        if (b->fd < 0) {
            ALOGE("SPRD 3G AT: connect(@Multiclient/@Multiclient2) failed (%s)", strerror(errno));
            return -1;
        }
        ALOGI("SPRD 3G AT: Connected natively to RILD @Multiclient socket (fd=%d)", b->fd);
    }
    return 0;
}

static int send_all(int fd, const void* buf, size_t len) {
    const uint8_t* p = (const uint8_t*)buf;
    size_t sent = 0;
    while (sent < len) {
        ssize_t n = send(fd, p + sent, len - sent, MSG_NOSIGNAL);
        if (n < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (n == 0) return -1;
        sent += (size_t)n;
    }
    return 0;
}

static int send_at_cmd(HAudioRil h, const char* atCmd) {
    if (!h || !atCmd || atCmd[0] == '\0')
        return -1;

    size_t at_len = strlen(atCmd);
    if (at_len > 900)
        return -1;

    size_t raw_len = at_len + 3;
    size_t padded_len = (raw_len + 3) & ~((size_t)3);
    size_t parcel_len = 12 + padded_len;

    uint8_t frame[4 + 12 + 960];
    if (4 + parcel_len > sizeof(frame))
        return -1;

    pthread_mutex_lock(&g_at_lock);
    MulticlientAtBridge* b = (MulticlientAtBridge*)h;

    int rc = -1;
    for (int attempt = 0; attempt < 2; attempt++) {
        if (ensure_connected_locked(b) != 0) {
            break;
        }

        int32_t tok = b->token++;
        if (b->token <= 0 || b->token > 1000000) b->token = 1;

        memset(frame, 0, 4 + parcel_len);
        uint32_t hdr = htonl((uint32_t)parcel_len);
        int32_t req_id = RIL_REQUEST_OEM_HOOK_RAW_ID;
        int32_t rlen = (int32_t)raw_len;
        memcpy(frame + 0, &hdr, 4);
        memcpy(frame + 4, &req_id, 4);
        memcpy(frame + 8, &tok, 4);
        memcpy(frame + 12, &rlen, 4);
        frame[16] = 0x30;
        frame[17] = 0x00;
        memcpy(frame + 18, atCmd, at_len);
        frame[18 + at_len] = 0x00;

        if (send_all(b->fd, frame, 4 + parcel_len) == 0) {
            drain_socket_nonblock(b->fd, 30);
            ALOGI("SPRD 3G AT -> '%s' (len=%zu, tok=%d) OK", atCmd, raw_len, tok);
            rc = 0;
            break;
        }

        ALOGW("SPRD 3G AT -> '%s' send failed (%s), reconnecting", atCmd, strerror(errno));
        close(b->fd);
        b->fd = -1;
    }

    pthread_mutex_unlock(&g_at_lock);
    return rc;
}

extern "C"
HAudioRil CreateAudioRil(void) {
    pthread_mutex_lock(&g_at_lock);
    if (g_bridge.fd >= 0) {
        close(g_bridge.fd);
        g_bridge.fd = -1;
    }
    g_bridge.token = 1;
    ALOGI("SPRD 3G AT: Native @Multiclient bridge initialized");
    pthread_mutex_unlock(&g_at_lock);
    return (HAudioRil)&g_bridge;
}

extern "C"
int DestroyAudioRil(HAudioRil client) {
    if (!client)
        return 0;

    pthread_mutex_lock(&g_at_lock);
    MulticlientAtBridge* b = (MulticlientAtBridge*)client;
    if (b->fd >= 0) {
        close(b->fd);
        b->fd = -1;
    }
    pthread_mutex_unlock(&g_at_lock);
    return 0;
}

extern "C"
int AudioRilsetVoicePath(HAudioRil client, int mode, int path) {
    (void)mode;
    if (!client || path == 0)
        return 0;

    const char* cmd = "AT+SSAM=0";
    if (path & AUDIO_DEVICE_OUT_WIRED_HEADSET) {
        cmd = "AT+SSAM=2";
    } else if (path & AUDIO_DEVICE_OUT_WIRED_HEADPHONE) {
        cmd = "AT+SSAM=4";
    } else if (path & (AUDIO_DEVICE_OUT_BLUETOOTH_SCO |
                       AUDIO_DEVICE_OUT_BLUETOOTH_SCO_HEADSET |
                       AUDIO_DEVICE_OUT_BLUETOOTH_SCO_CARKIT)) {
        cmd = "AT+SSAM=5";
    } else if (path & AUDIO_DEVICE_OUT_SPEAKER) {
        cmd = "AT+SSAM=1";
    } else {
        cmd = "AT+SSAM=0";
    }
    ALOGI("AudioRilsetVoicePath: mode=%d path=0x%x -> %s", mode, path, cmd);
    return send_at_cmd(client, cmd);
}

extern "C"
int AudioRilsetVoiceVolume(HAudioRil client, int path, float volume) {
    (void)path;
    if (!client)
        return 0;

    if (volume < 0.0f) volume = 0.0f;
    if (volume > 1.0f) volume = 1.0f;
    int level = (int)(volume * 6.0f) + 1;
    if (level > 6) level = 6;
    if (level < 1) level = 1;

    char cmd[32];
    snprintf(cmd, sizeof(cmd), "AT+VGR=%d", level);
    return send_at_cmd(client, cmd);
}

extern "C"
int AudioRilsetTxMute(HAudioRil client, bool value) {
    if (!client)
        return 0;
    return send_at_cmd(client, value ? "AT+CMUT=1" : "AT+CMUT=0");
}

extern "C"
int AudioRilsetRxMute(HAudioRil client, bool value) {
    if (!client)
        return 0;
    return send_at_cmd(client, value ? "AT+SDMUT=1" : "AT+SDMUT=0");
}

extern "C"
void AudioRilsetExtraVolume(HAudioRil client, bool value) {
    if (!client)
        return;
    char cmd[64];
    snprintf(cmd, sizeof(cmd), "AT+SPAUDIOCONFIG=extravgr,%d,4096", value ? 1 : 0);
    send_at_cmd(client, cmd);
}

extern "C"
void AudioRilsetScoSolution(HAudioRil client, bool value, int port) {
    (void)client; (void)value; (void)port;
}

extern "C"
void AudioRilsetLoopback(HAudioRil client, int mode, int route, int flag) {
    (void)client; (void)mode; (void)route; (void)flag;
}

extern "C"
void AudioRilsetRealCallStatus(HAudioRil client, bool value) {
    (void)client;
    ALOGD("AudioRilsetRealCallStatus: value=%d", value ? 1 : 0);
}
#else
extern "C"
HAudioRil CreateAudioRil(void) {
    android::SecRil *client = NULL;
    client = new android::SecRil();
    if (client == NULL) ALOGE("load audio ril fail");
    return (HAudioRil)client;
}
extern "C" int DestroyAudioRil(HAudioRil client) {
    int ret = 0;
    if (client == NULL) return ret;
    ret = ((android::SecRil *)client)->close();
    delete client;
    return ret;
}
extern "C" int AudioRilsetVoicePath(HAudioRil client, int mode, int path) {
    return client ? ((android::SecRil *)client)->setVoicePath(mode, path) : 0;
}
extern "C" int AudioRilsetVoiceVolume(HAudioRil client, int path, float volume) {
    return client ? ((android::SecRil *)client)->setVoiceVolume(path, volume*5) : 0;
}
extern "C" int AudioRilsetTxMute(HAudioRil client, bool value) {
    return client ? ((android::SecRil *)client)->setTxMute(value) : 0;
}
extern "C" int AudioRilsetRxMute(HAudioRil client, bool value) {
    return client ? ((android::SecRil *)client)->setRxMute(value) : 0;
}
extern "C" void AudioRilsetExtraVolume(HAudioRil client, bool value) {
    if (client) ((android::SecRil *)client)->setExtraVolume(value);
}
extern "C" void AudioRilsetScoSolution(HAudioRil client, bool value, int port) {
    if (client) ((android::SecRil *)client)->setScoSolution(value, port);
}
extern "C" void AudioRilsetLoopback(HAudioRil client, int mode, int route, int flag) {
    if (client) ((android::SecRil *)client)->setLoopback(mode, route, flag);
}
extern "C" void AudioRilsetRealCallStatus(HAudioRil client, bool value) {
    if (client) ((android::SecRil *)client)->setRealCallStatus(value);
}
#endif
