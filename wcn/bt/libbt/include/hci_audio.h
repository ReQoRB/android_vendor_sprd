/* Android 10 compatibility header for SPRD libbt-vendor */
#ifndef HCI_AUDIO_H
#define HCI_AUDIO_H

#include <stdint.h>
#include "bt_vendor_lib.h"

typedef enum {
    SCO_STATE_OFF = 0,
    SCO_STATE_OFF_TRANSFER,
    SCO_STATE_ON,
    SCO_STATE_SETUP_WBS,
    SCO_STATE_SETUP_CVSD,
} sco_state_t;

typedef enum {
    SCO_CODEC_NONE = 0x0000,
    SCO_CODEC_CVSD = 0x0001,
    SCO_CODEC_MSBC = 0x0002,
} sco_codec_t;

#endif /* HCI_AUDIO_H */
