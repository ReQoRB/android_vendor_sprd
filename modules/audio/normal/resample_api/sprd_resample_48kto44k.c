#define LOG_TAG "sprdresample"
#include "sprd_resample_48kto44k.h"
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <utils/Log.h>

#define SRC_SAMPLE_RATE  48000
#define DEST_SAMPLE_RATE 44100
#define NR_UNIT          1920
#define RATIO_NUM        160   /* 48000 / 300 */
#define RATIO_DEN        147   /* 44100 / 300 */

typedef struct tResample48kto44k {
    callback read_data;
    void *data_handle;
    int channel;
    uint8_t *in_buf;
    uint8_t *store_buf;
    int store_cap;
    int store_bytes;
    int store_off;
    int16_t prev_sample[2];
    int has_prev;
    int64_t phase_num; /* 147 * input_frame_pos */
} T_TRANSFORM48K_TO_44K;

transform_handle SprdSrc_To_44K_Init(callback get_proc_data, void *data_handle, int request_channel) {
    T_TRANSFORM48K_TO_44K *t = (T_TRANSFORM48K_TO_44K *)calloc(1, sizeof(*t));
    if (!t) return NULL;
    t->channel = (request_channel == 1) ? 1 : 2;
    t->read_data = get_proc_data;
    t->data_handle = data_handle;
    t->in_buf = (uint8_t *)calloc(1, NR_UNIT);
    t->store_cap = NR_UNIT * 2;
    t->store_buf = (uint8_t *)calloc(1, t->store_cap);
    if (!t->in_buf || !t->store_buf) {
        free(t->in_buf);
        free(t->store_buf);
        free(t);
        return NULL;
    }
    return (transform_handle)t;
}

int SprdSrc_To_44K_DeInit(transform_handle handle) {
    T_TRANSFORM48K_TO_44K *t = (T_TRANSFORM48K_TO_44K *)handle;
    if (!t) return 0;
    free(t->in_buf);
    free(t->store_buf);
    free(t);
    return 0;
}

static int resample_chunk_48k_to_44k(T_TRANSFORM48K_TO_44K *t, const int16_t *in, int in_frames, int16_t *out, int max_out_frames) {
    int ch = t->channel;
    int out_frames = 0;
    int64_t total_num = (int64_t)in_frames * RATIO_DEN;

    while (t->phase_num < total_num && out_frames < max_out_frames) {
        int idx = (int)(t->phase_num / RATIO_DEN);
        int frac = (int)(t->phase_num % RATIO_DEN);
        for (int c = 0; c < ch; c++) {
            int32_t s0;
            if (idx == 0) {
                s0 = t->has_prev ? t->prev_sample[c] : in[c];
            } else {
                s0 = in[(idx - 1) * ch + c];
            }
            int32_t s1 = in[idx * ch + c];
            int32_t v = s0 + ((s1 - s0) * frac) / RATIO_DEN;
            if (v > 32767) v = 32767;
            else if (v < -32768) v = -32768;
            out[out_frames * ch + c] = (int16_t)v;
        }
        out_frames++;
        t->phase_num += RATIO_NUM;
    }

    if (in_frames > 0) {
        for (int c = 0; c < ch; c++) {
            t->prev_sample[c] = in[(in_frames - 1) * ch + c];
        }
        t->has_prev = 1;
    }
    t->phase_num -= total_num;
    if (t->phase_num < 0) t->phase_num = 0;
    return out_frames;
}

int SprdSrc_To_44K(transform_handle handle, void *buffer, int bytes) {
    T_TRANSFORM48K_TO_44K *t = (T_TRANSFORM48K_TO_44K *)handle;
    if (!t || !buffer || bytes <= 0 || !t->read_data) return -1;

    int frame_bytes = t->channel * 2;
    int written = 0;
    int ret = 0;

    while (written < bytes) {
        if (t->store_bytes > 0) {
            int take = bytes - written;
            if (take > t->store_bytes) take = t->store_bytes;
            memcpy((uint8_t *)buffer + written, t->store_buf + t->store_off, take);
            written += take;
            t->store_off += take;
            t->store_bytes -= take;
            if (t->store_bytes == 0) t->store_off = 0;
            continue;
        }

        ret = t->read_data(t->data_handle, t->in_buf, NR_UNIT);
        if (ret < 0) {
            ALOGE("get nr data error");
            return -1;
        }

        int in_frames = NR_UNIT / frame_bytes;
        int out_frames = resample_chunk_48k_to_44k(
            t, (const int16_t *)t->in_buf, in_frames,
            (int16_t *)t->store_buf, t->store_cap / frame_bytes
        );
        t->store_off = 0;
        t->store_bytes = out_frames * frame_bytes;
        if (t->store_bytes == 0) break;
    }
    return ret;
}
