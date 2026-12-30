// SPDX-License-Identifier: AGPL-3.0-or-later
// Shared by the state tests: where things are in the file, files with one value
// changed and correct checksums, and rendering.
#ifndef STATE_FILE_H
#define STATE_FILE_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "dt.h"

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)

// The header sector (save_begin, store63 in the firmware).
enum { H_TEMPO = 20, H_PARTS = 22, H_MIX = 307, H_LFO = 310, H_DUCK = 386, H_MASTER = 387,
       H_SYNTH = 392, H_SCALE = 456, H_ROOT = 457, H_CHORD = 458, H_TOUCH = 459, H_TRIM = 460, H_CRC = 508 };
// The sequencer's project (groove.c).
enum { SONG = 1024, SONG_BYTES = 263312, PATTERNS = SONG + 80, PATTERN_BYTES = 32904, PART_BYTES = 2056,
       PART1 = PATTERNS + 8, STEP1 = PART1 + 8 };
// The plugin's own section (t_extra in arm_app.c).
enum { EXTRA = 517 * 512, X_VERSION = EXTRA + 8, X_SIZE = X_VERSION + 4,
       X_LIMITER = X_SIZE + 4, X_VOICES, X_CHANCE, X_CURVE, X_FADER, X_REPEAT,
       X_MIX, X_MIX_STORED = X_MIX + 192, X_MIX_BLEND, X_BANKS, X_BANKS_STORED = X_BANKS + 4,
       X_PLAY_MODE, X_SCENE, X_SCENE_MUTES, X_LOCKS = X_SCENE_MUTES + 2, X_PART = X_LOCKS + 2,
       X_PADS, X_XY, X_KNOBS, X_OCTAVE, X_KICK, X_RGB, X_SCREEN, X_LIGHTS,
       X_BUTTONS, X_ROLES = X_BUTTONS + 96, X_ASSIGN = X_ROLES + 3, X_MEMORY,
       X_REC, X_SOURCE, X_THRESHOLD, X_RATE, X_INFO, X_SAMPLES = X_INFO + 8, X_CRC = X_SAMPLES + 4 * 4096 };
_Static_assert(X_CRC + 4 == DT_STATE_BYTES, "the plugin's section");

static uint8_t now[DT_STATE_BYTES], bad[DT_STATE_BYTES];

static float ms(int n) {
    float l[48], r[48], max = 0;
    while (n--) {
        dt_render(l, r, 48);
        for (int i = 0; i < 48; i++) max = fmaxf(max, fmaxf(fabsf(l[i]), fabsf(r[i])));
    }
    return max;
}
static int silent(void) { ms(5000); return ms(1000) == 0; }

// Does a save give exactly these bytes?
static int saves(const uint8_t *want) {
    return dt_state_save(now, sizeof now) == sizeof now && !memcmp(now, want, sizeof now);
}

static uint32_t crc(const uint8_t *p, unsigned n) {
    uint32_t x = ~0u;
    while (n--) { x ^= *p++; for (int i = 0; i < 8; i++) x = x >> 1 ^ (x & 1 ? 0xedb88320u : 0); }
    return ~x;
}
static void put32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = v >> 8 * i; }
static void seal(uint8_t *f) {
    put32(f + 512 + 16, crc(f + SONG, SONG_BYTES));
    put32(f + 512 + 508, crc(f + 512, 508));
    put32(f + 16, crc(f + 512, EXTRA - 512));
    put32(f + H_CRC, crc(f, H_CRC));
    put32(f + X_CRC, crc(f + EXTRA, X_CRC - EXTRA));
}
// Is a copy of `good` with one other value refused, although its checksums are right?
static int refuses(const uint8_t *good, unsigned at, unsigned value) {
    memcpy(bad, good, sizeof bad);
    bad[at] = value;
    seal(bad);
    if (!dt_state_load(bad, sizeof bad)) return 1;
    printf("accepted %u at %u\n", value, at);
    return 0;
}

#endif
