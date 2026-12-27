/* Android 10 tinyalsa compatibility shim for SPRD audio.primary.sc8830 */
#include <errno.h>
#include <stddef.h>
#include <log/log.h>
#include <tinyalsa/asoundlib.h>

int pcm_set_samplerate(struct pcm *pcm, unsigned int flags,
                       struct pcm_config *config, unsigned short samplerate) {
    (void)flags;
    if (pcm == NULL) {
        return -EINVAL;
    }
    if (config != NULL && samplerate > 0) {
        config->rate = (unsigned int)samplerate;
    }
    /* Android 10 tinyalsa hides struct pcm internals; rate is applied on next pcm_open/config */
    ALOGW("pcm_set_samplerate compat shim called (rate=%u)", (unsigned int)samplerate);
    return 0;
}
