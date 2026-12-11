#define LOG_TAG "wrap_AudioRil"

#include <unistd.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <sys/types.h>
#include <utils/Log.h>
#include <utils/String8.h>

#ifdef SPRD_USE_SECRIL_AT
#include <dlfcn.h>
#include <system/audio.h>
#else
#include <libaudio-ril.h>
#endif

#include "libaudioril.h"

#ifdef SPRD_USE_SECRIL_AT
/*
 * REQO v45: Native SC8830 3G WCDMA AT bridge via stock libsecril-client.so (@Multiclient).
 * Matches stock SM-J320H libatchannel.so sendAt() OEM hook raw payload:
 *   buf[0] = 0x30 ('0'), buf[1] = 0x00, buf[2..len+1] = atCmd, buf[len+2] = 0x00
 */
typedef void* (*fn_OpenClient_RILD)(void);
typedef int   (*fn_CloseClient_RILD)(void*);
typedef int   (*fn_isConnected_RILD)(void*);
typedef int   (*fn_Connect_RILD)(void*);
typedef int   (*fn_Connect_RILD_Second)(void*);
typedef int   (*fn_InvokeOemRequestHookRaw)(void*, char*, size_t);

struct SecRilAtBridge {
    void* dl;
    void* client;
    fn_OpenClient_RILD pOpen;
    fn_CloseClient_RILD pClose;
    fn_isConnected_RILD pIsConnected;
    fn_Connect_RILD pConnect;
    fn_Connect_RILD_Second pConnectSecond;
    fn_InvokeOemRequestHookRaw pInvokeRaw;
};

static pthread_mutex_t g_at_lock = PTHREAD_MUTEX_INITIALIZER;
static SecRilAtBridge g_bridge = {0};

static int ensure_connected_locked(SecRilAtBridge* b) {
    if (!b || !b->pOpen || !b->pIsConnected || !b->pConnect || !b->pInvokeRaw)
        return -1;

    if (!b->client) {
        b->client = b->pOpen();
        if (!b->client) {
            ALOGE("SPRD 3G AT: OpenClient_RILD() failed");
            return -1;
        }
    }

    if (!b->pIsConnected(b->client)) {
        int rc = b->pConnect(b->client);
        if (rc != 0 && b->pConnectSecond) {
            ALOGW("SPRD 3G AT: Connect_RILD() failed (%d), trying Connect_RILD_Second()", rc);
            rc = b->pConnectSecond(b->client);
        }
        if (rc != 0) {
            ALOGE("SPRD 3G AT: Connect_RILD() failed (%d)", rc);
            return -1;
        }
        ALOGI("SPRD 3G AT: Connected to RILD Multiclient socket");
    }
    return 0;
}

static int send_at_cmd(HAudioRil h, const char* atCmd) {
    if (!h || !atCmd || atCmd[0] == '\0')
        return -1;

    size_t len = strlen(atCmd);
    if (len > 1000)
        return -1;

    char buf[1024];
    memset(buf, 0, sizeof(buf));
    buf[0] = 0x30;
    buf[1] = 0x00;
    memcpy(buf + 2, atCmd, len);
    buf[len + 2] = 0x00;

    pthread_mutex_lock(&g_at_lock);
    SecRilAtBridge* b = (SecRilAtBridge*)h;
    int rc = ensure_connected_locked(b);
    if (rc == 0) {
        rc = b->pInvokeRaw(b->client, buf, len + 3);
        ALOGI("SPRD 3G AT -> '%s' (len=%zu) ret=%d", atCmd, len + 3, rc);
        if (rc != 0 && b->pClose && b->client) {
            b->pClose(b->client);
            b->client = NULL;
        }
    }
    pthread_mutex_unlock(&g_at_lock);
    return rc;
}

extern "C"
HAudioRil CreateAudioRil(void) {
    pthread_mutex_lock(&g_at_lock);
    memset(&g_bridge, 0, sizeof(g_bridge));
    g_bridge.dl = dlopen("libsecril-client.so", RTLD_NOW);
    if (!g_bridge.dl) {
        ALOGE("SPRD 3G AT: dlopen(libsecril-client.so) failed: %s", dlerror());
        pthread_mutex_unlock(&g_at_lock);
        return NULL;
    }

    g_bridge.pOpen          = (fn_OpenClient_RILD)dlsym(g_bridge.dl, "OpenClient_RILD");
    g_bridge.pClose         = (fn_CloseClient_RILD)dlsym(g_bridge.dl, "CloseClient_RILD");
    g_bridge.pIsConnected   = (fn_isConnected_RILD)dlsym(g_bridge.dl, "isConnected_RILD");
    g_bridge.pConnect       = (fn_Connect_RILD)dlsym(g_bridge.dl, "Connect_RILD");
    g_bridge.pConnectSecond = (fn_Connect_RILD_Second)dlsym(g_bridge.dl, "Connect_RILD_Second");
    g_bridge.pInvokeRaw     = (fn_InvokeOemRequestHookRaw)dlsym(g_bridge.dl, "InvokeOemRequestHookRaw");

    if (!g_bridge.pOpen || !g_bridge.pIsConnected || !g_bridge.pConnect || !g_bridge.pInvokeRaw) {
        ALOGE("SPRD 3G AT: missing symbols in libsecril-client.so");
        dlclose(g_bridge.dl);
        memset(&g_bridge, 0, sizeof(g_bridge));
        pthread_mutex_unlock(&g_at_lock);
        return NULL;
    }

    ALOGI("SPRD 3G AT: libsecril-client.so bridge initialized (lazy @Multiclient connect)");
    pthread_mutex_unlock(&g_at_lock);
    return (HAudioRil)&g_bridge;
}

extern "C"
int DestroyAudioRil(HAudioRil client) {
    if (!client)
        return 0;

    pthread_mutex_lock(&g_at_lock);
    SecRilAtBridge* b = (SecRilAtBridge*)client;
    if (b->client && b->pClose) {
        b->pClose(b->client);
        b->client = NULL;
    }
    if (b->dl) {
        dlclose(b->dl);
        b->dl = NULL;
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
