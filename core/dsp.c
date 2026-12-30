// SPDX-License-Identifier: AGPL-3.0-or-later
// The DSP engine, unchanged. It is one translation unit on the Blackfin and
// stays one here; module_init/process/set_param come out of this file.
#include "../firmware/dsp/src/modules/monosynth/monosynth.c"
#include "access.h"

unsigned dsp_fader(void) { return xf51; }
unsigned dsp_repeat(void) { return param[DT_REPEAT]; }

unsigned dsp_sample(unsigned slot, const uint8_t **data) {
    if (!(loaded & (1u << slot))) return 0;
    *data = (const uint8_t *)pool.pcm[slot];
    return (length72[slot] ? length72[slot] : SAMPLE_BYTES) | speed71[slot] << 13;
}
