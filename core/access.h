// SPDX-License-Identifier: AGPL-3.0-or-later
// What the wrapper files tell each other about the firmware's static state.
// Not for the plugin.
#ifndef ACCESS_H
#define ACCESS_H

#include <stdint.h>

/*----- native_app.c: sequencer ----------------------------------------*/

// The sequencer refuses to be saved while it plays. A save only reads the
// project, so clear the flag for the duration of one: returns the old value.
unsigned native_set_playing(unsigned on);

// How patterns are played: mode 1 = pattern or scene, 2 = chain. scene is 255
// when none is active. A scene has its own mutes, which are not in the pattern.
typedef struct { unsigned mode, scene, mutes; } t_play;
t_play native_get_play(void);
void native_set_play(t_play play);

// The one byte per part that the firmware's valid() does not check: swing and
// humanise. blob is what buffer() holds.
unsigned native_groove_ok(const uint8_t *blob);

/*----- dsp.c: settings the app sends but does not remember, samples ----*/

#define SAMPLE_BYTES 4096

unsigned dsp_fader(void);
unsigned dsp_repeat(void);
// 0 = slot is empty, else length | speed << 13, as DSP parameter 0x3130 + slot
// says (but that one does not answer during playback).
unsigned dsp_sample(unsigned slot, const uint8_t **data);

#endif
