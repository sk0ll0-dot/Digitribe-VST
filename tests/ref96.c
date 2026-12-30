// SPDX-License-Identifier: AGPL-3.0-or-later
// Writes the firmware's own host render (render96.c) to a file, for test_dsp.
// render96.c includes the whole engine, so this must not link with dtcore.
#include "render96.c"
#include "hit.h"

int main(int argc, char **argv) {
    static int16_t pcm[HIT_FRAMES * 2];
    FILE *f;
    if (argc != 2 || !(f = fopen(argv[1], "wb"))) return 1;
    start96();
    hit96(HIT_PART, HIT_NOTE, HIT_VELOCITY, HIT_GATE);
    render96(pcm, HIT_FRAMES);
    size_t n = fwrite(pcm, sizeof pcm, 1, f);
    return fclose(f) || n != 1;
}
