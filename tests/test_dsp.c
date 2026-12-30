// SPDX-License-Identifier: AGPL-3.0-or-later
// The engine in dtcore makes sound, and the same sound as render96.c.
#include <stdio.h>
#include <string.h>
#include "module.h"
#include "engine51.h"
#include "hit.h"

int main(int argc, char **argv) {
    static int16_t pcm[HIT_FRAMES * 2], ref[HIT_FRAMES * 2];
    fract32 in[2] = {0, 0}, out[2];
    int peak = 0, i;
    FILE *f;

    module_init();
    // V51_HIT packs part | note<<4 | velocity<<11 | gate<<18.
    module_set_param(V51_HIT, HIT_PART | (HIT_NOTE << 4) |
                                  (HIT_VELOCITY << 11) | (HIT_GATE << 18));
    for (i = 0; i < HIT_FRAMES * 2; i += 2) {
        module_process(in, out);
        pcm[i] = out[0] >> 16;  // render96 keeps the top 16 bits
        pcm[i + 1] = out[1] >> 16;
    }
    for (i = 0; i < HIT_FRAMES * 2; i++) {
        int a = pcm[i] < 0 ? -pcm[i] : pcm[i];
        if (a > peak) peak = a;
    }
    printf("peak %d\n", peak);
    if (!peak) return puts("FAIL: silence"), 1;

    if (argc != 2 || !(f = fopen(argv[1], "rb")))
        return puts("FAIL: no reference file"), 1;
    size_t n = fread(ref, sizeof ref, 1, f);
    fclose(f);
    if (n != 1) return puts("FAIL: short reference file"), 1;
    for (i = 0; i < HIT_FRAMES * 2; i++)
        if (pcm[i] != ref[i]) {
            printf("FAIL: frame %d channel %d: %d, render96 %d\n",
                   i / 2, i & 1, pcm[i], ref[i]);
            return 1;
        }
    puts("PASS: matches render96");
    return 0;
}
