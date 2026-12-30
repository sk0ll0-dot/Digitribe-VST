// SPDX-License-Identifier: AGPL-3.0-or-later
// The sequencer (native.c includes groove.c). Wrapped so that later code can
// reach its static state from this file.

// native_init fills its test memory with truncated addresses. Harmless on 64-bit.
#pragma GCC diagnostic ignored "-Wpointer-to-int-cast"
#include "../firmware/cpu/native.c"
#include "access.h"

unsigned native_set_playing(unsigned on) {
    unsigned was = playing;
    playing = on;
    return was;
}

t_play native_get_play(void) {
    // Without a scene the scene's mutes are left over from the last one.
    return (t_play){mode, current, current < 16 ? overrideMask : 0};
}

void native_set_play(t_play play) {
    modeSet(play.mode);
    current = play.scene;
    overrideMask = play.mutes;
}

unsigned native_groove_ok(const uint8_t *blob) {
    const Project *p = (const Project *)(blob + 512);  // all bytes: no alignment
    for (U b = 0; b < 8; b++)
        for (U t = 0; t < 16; t++) {
            U groove = p->pat[b].p[t].reserved;
            if ((groove & 15) > 9 || groove >> 4 > 8) return 0;
        }
    return 1;
}
