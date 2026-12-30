// SPDX-License-Identifier: AGPL-3.0-or-later
// The project goes into the DAW's file and comes back, whatever is playing.
// Bad files change nothing.
#include <stdlib.h>
#include "engine51.h"   // E_COUNT, P_COUNT, P_*
#include "state_file.h"
#include "svc_panel.h"  // LED_PLAY, LED_STOP

// From the firmware's sequencer (groove.c, native.c) and engine.
extern unsigned ticks(void), running(void);
extern unsigned native_step_on(unsigned part, unsigned step), native_part(void);
extern unsigned char native_flash[16];
extern int module_get_param(unsigned short);
extern void module_set_param(unsigned short, int);

enum { REC = 0, PLAY = 2, SHIFT = 10, KEYS = 23 };    // button ids, from btn_default
enum { OSC_ENC = 1, SPEED_KNOB = 10 };
enum { DSP_BPM = 38, DSP_HIT = 0x3116, DSP_LOADED = 0x3104 };       // DSP parameter ids
static uint8_t a[DT_STATE_BYTES], b[DT_STATE_BYTES];


static void select_part(unsigned part) {
    dt_button(SHIFT, 1); dt_pad(part, 100, 1); dt_pad(part, 100, 0); dt_button(SHIFT, 0);
}
static void tap(unsigned button) { dt_button(button, 1); dt_button(button, 0); }
static void tap_pad(unsigned pad) { dt_pad(pad, 100, 1); dt_pad(pad, 100, 0); }

// How loud the engine plays a part, whatever the app thinks.
static float loudness(unsigned part) {
    module_set_param(DSP_HIT, part | 60 << 4 | 100 << 11 | 6 << 18);
    float level = ms(500);
    ms(5000);
    return level;
}

static int write_file(const char *name, const uint8_t *data) {
    FILE *f = fopen(name, "wb");
    int ok = f && fwrite(data, DT_STATE_BYTES, 1, f) == 1;
    return f ? !fclose(f) && ok : 0;
}
static int read_file(const char *name, uint8_t *data) {
    FILE *f = fopen(name, "rb");
    int ok = f && fread(data, DT_STATE_BYTES, 1, f) == 1;
    if (f) fclose(f);
    return ok;
}

/*----- Tests ----------------------------------------------------------*/

static int save_run(const char *file) {
    dt_init();
    CHECK(ms(7000) == 0);
    CHECK(dt_state_save(a, sizeof a) == sizeof a);
    CHECK(dt_state_save(b, sizeof b - 1) == 0);  // does not fit
    float loud = loudness(15);
    CHECK(loud > 0.01f);

    // Another project: a step, an engine, a level and the tempo.
    unsigned step2 = native_step_on(0, 1);
    tap_pad(1);
    dt_encoder(OSC_ENC, 1);
    select_part(15);
    dt_midi(0xb0, 7, 0);
    dt_button(SHIFT, 1); dt_knob(SPEED_KNOB, 0); dt_button(SHIFT, 0);
    ms(200);
    CHECK(dt_state_save(b, sizeof b) == sizeof b);
    CHECK(b[H_TEMPO] == 80 && b[H_PARTS + P_ENGINE] != a[H_PARTS + P_ENGINE]);
    CHECK(native_step_on(0, 1) != step2 && loudness(15) < loud / 100);

    // Back and forth. A save right after the load has it all, and so has the
    // engine: tempo and part 16's level (the last part to be sent).
    CHECK(dt_state_load(a, sizeof a) == 1);
    CHECK(saves(a) && native_step_on(0, 1) == step2 && module_get_param(DSP_BPM) == 174);
    CHECK(loudness(15) > loud / 2 && saves(a));
    CHECK(dt_state_load(b, sizeof b) == 1);
    CHECK(saves(b) && native_step_on(0, 1) != step2 && module_get_param(DSP_BPM) == 80);
    CHECK(loudness(15) < loud / 100 && saves(b));

    // Loads and edits in a row, without audio in between: the last load counts.
    CHECK(dt_state_load(b, sizeof b) && dt_state_load(a, sizeof a) && dt_state_load(b, sizeof b));
    for (int i = 0; i < 20; i++) { dt_encoder(OSC_ENC, 1); dt_encoder(OSC_ENC, -1); }
    CHECK(dt_state_load(a, sizeof a) && saves(a));
    CHECK(loudness(15) > loud / 2 && saves(a));

    CHECK(native_part() == 0);  // the selected part belongs to the project

    // Saving during playback, with REC armed too: same bytes, nothing stops.
    dt_sync_start();
    for (int i = 0; i < 30; i++) { dt_sync_clock(); ms(15); }
    unsigned at = ticks();
    CHECK(saves(a));
    CHECK(running() && ticks() == at);
    tap(REC);
    CHECK(saves(a));
    ms(100);
    CHECK(dt_led(LED_REC));
    tap(REC);
    float played = 0;
    for (int i = 0; i < 48; i++) { dt_sync_clock(); played = fmaxf(played, ms(15)); }
    CHECK(ticks() == at + 48 * 4 && played > 0.01f);
    CHECK(dt_led(LED_PLAY) && saves(a));

    // Loading during playback stops it. Start works again at once, from step 1.
    tap(REC);
    ms(100);
    CHECK(dt_led(LED_REC));
    CHECK(dt_state_load(b, sizeof b) == 1);
    CHECK(!running() && saves(b));
    ms(100);
    CHECK(dt_led(LED_STOP) && !dt_led(LED_PLAY) && !dt_led(LED_REC));
    CHECK(dt_state_load(a, sizeof a) == 1);
    dt_sync_start();
    dt_sync_clock();
    CHECK(running() && ticks() == 4 && native_flash[0]);
    dt_sync_stop();
    CHECK(silent());

    // Part 1 with an ADSR: a held note sounds until its note-off...
    memcpy(b, a, sizeof b);
    b[H_SYNTH] |= 32;
    seal(b);
    CHECK(dt_state_load(b, sizeof b) == 1 && saves(b));
    dt_midi(0x90, 60, 100);
    ms(5000);
    CHECK(ms(100) > 0.01f);
    dt_midi(0x80, 60, 0);
    CHECK(silent());
    // ...or until a load. Its late note-off then ends no other note. The same for
    // a pad in keyboard mode: pad 1 is note 48.
    for (int pad = 0; pad < 2; pad++) {
        unsigned note = pad ? 48 : 60;
        if (pad) { tap(KEYS); dt_pad(0, 100, 1); } else dt_midi(0x90, 60, 100);
        ms(5000);
        CHECK(ms(100) > 0.01f);
        CHECK(dt_state_load(b, sizeof b) == 1);
        CHECK(silent());
        module_set_param(DSP_HIT, 0 | note << 4 | 100 << 11 | 6 << 18 | 1 << 23);
        ms(1000);
        if (pad) dt_pad(0, 0, 0); else dt_midi(0x80, 60, 0);
        ms(5000);
        CHECK(ms(100) > 0.01f);
        CHECK(dt_state_load(b, sizeof b) == 1);
        CHECK(silent());
    }

    // Bad data is refused, playing or not, and changes nothing.
    dt_sync_start();
    dt_sync_clock();
    CHECK(!dt_state_load(a, 0) && !dt_state_load(a, 100));
    CHECK(!dt_state_load(a, EXTRA));  // a slot without the plugin's section
    CHECK(!dt_state_load(a, sizeof a - 1) && !dt_state_load(a, sizeof a + 1));
    memset(bad, 0, sizeof bad);
    CHECK(!dt_state_load(bad, sizeof bad));
    srand(5);
    for (int i = 0; i < 5; i++) {
        for (unsigned k = 0; k < sizeof bad; k++) bad[k] = rand() >> 7;
        CHECK(!dt_state_load(bad, 100) && !dt_state_load(bad, sizeof bad));
        memcpy(bad, "DT53SAVE", 8);
        CHECK(!dt_state_load(bad, sizeof bad));
    }
    // One flipped bit: anywhere in the three headers, and all over the patterns.
    for (unsigned k = 0; k < sizeof a; k += k < 1024 || (k >= EXTRA && k < X_SAMPLES) ? 1 : 997) {
        memcpy(bad, a, sizeof bad);
        bad[k] ^= 1 << k % 8;
        CHECK(!dt_state_load(bad, sizeof bad));
    }
    memcpy(bad, a, sizeof bad);
    bad[EXTRA - 1] ^= 1;  // padding: only the outer checksum covers it
    CHECK(!dt_state_load(bad, sizeof bad));
    // Right checksums, impossible values.
    static const struct { unsigned at, value; } wrong[] = {
        {0, 'X'}, {13, 0}, {H_TEMPO, 79}, {H_TEMPO, 241},
        {H_PARTS + P_ENGINE, E_COUNT}, {H_PARTS + 15 * P_COUNT + P_ENGINE, 255},
        {H_PARTS + P_IFX, 24}, {H_PARTS + 15 * P_COUNT + P_IFXON, 2},
        {300, 0}, {H_MIX, 129}, {H_LFO, 11}, {H_LFO + 15 * 4 + 3, 8}, {374, 0},
        {H_DUCK, 241}, {H_MASTER, 2}, {388, 0}, {H_SYNTH, 64}, {H_SYNTH + 15 * 4, 28},
        {H_SCALE, 7}, {H_ROOT, 12}, {H_CHORD, 3}, {H_TOUCH, 17},
        {H_TRIM, 63 | 1 << 6}, {H_TRIM + 15 * 3, 63 | 1 << 6},  // start 63 + end 1
        {512, 'X'}, {512 + 4, 1}, {512 + 5, 3}, {512 + 5, 5}, {512 + 12, 0},
        {SONG, 39}, {SONG + 2, 8}, {SONG + 3, 65}, {SONG + 4 + 63, 8},
        {PATTERNS, 0}, {PATTERNS, 129}, {PATTERNS + 1, 9}, {PATTERNS + 8, 0},
        {PART1 + 7, 10}, {PART1 + 7, 9 << 4},  // swing, humanise
        {PATTERNS + 7 * PATTERN_BYTES + 8 + 15 * PART_BYTES + 7, 10},
        {STEP1 + 1, 128}, {STEP1 + 2, 0}, {STEP1 + 5, 9}, {STEP1 + 6, 240}, {STEP1 + 8, 128},
        {EXTRA, 'X'}, {X_VERSION, 2}, {X_SIZE, 0}, {X_LIMITER, 2}, {X_VOICES, 10}, {X_CHANCE, 2},
        {X_CURVE, 4}, {X_REPEAT, 4}, {X_MIX_STORED, 4}, {X_MIX_BLEND, 101}, {X_BANKS_STORED, 4},
        {X_PLAY_MODE, 0}, {X_PLAY_MODE, 3}, {X_SCENE, 16}, {X_SCENE_MUTES, 1},
        {X_PART, 16}, {X_PADS, 5}, {X_XY, 6}, {X_KNOBS, 2}, {X_OCTAVE, 0}, {X_OCTAVE, 9}, {X_KICK, 2},
        {X_RGB, 10}, {X_SCREEN, 0}, {X_SCREEN, 8}, {X_LIGHTS, 4}, {X_BUTTONS + 95, 44},
        {X_BUTTONS + PLAY, 0}, {X_BUTTONS + 9, 0}, {X_BUTTONS + SHIFT, 0}, {X_ROLES + 2, 128},
        {X_ASSIGN, 0}, {X_ASSIGN, 44}, {X_ASSIGN, 19}, {X_MEMORY, 5}, {X_REC, 3},
        {X_SOURCE, 3}, {X_THRESHOLD, 16}, {X_RATE, 4}, {X_INFO, 63}, {X_INFO + 7, 0x1f},
    };
    for (unsigned i = 0; i < sizeof wrong / sizeof *wrong; i++)
        CHECK(refuses(a, wrong[i].at, wrong[i].value));
    // A scene needs pattern mode.
    memcpy(bad, a, sizeof bad);
    bad[X_PLAY_MODE] = 2; bad[X_SCENE] = 3;
    seal(bad);
    CHECK(!dt_state_load(bad, sizeof bad));
    CHECK(running() && ticks() == 4 && saves(b));
    dt_sync_clock();
    CHECK(ticks() == 8);
    dt_sync_stop();
    CHECK(silent() && saves(b));

    // For the second run: a project that differs from the one after boot.
    memcpy(b, a, sizeof b);
    b[H_TEMPO] = 97;
    b[H_PARTS + 15 * P_COUNT + P_LEVEL] = 0;
    b[STEP1 + 16] ^= 1;  // step 2 of part 1
    b[X_LOCKS] = 4;
    b[X_INFO + 2 * 2 + 1] = 4096 >> 8;  // a sample in slot 3
    for (int i = 0; i < 4096; i++) b[X_SAMPLES + 2 * 4096 + i] = i * 7;
    seal(b);
    CHECK(write_file(file, b));
    puts("PASS: state round trip");
    return 0;
}

static int load_run(const char *file) {
    CHECK(read_file(file, b));
    // Before boot there is no project.
    CHECK(dt_state_save(a, sizeof a) == 0);
    CHECK(dt_state_load(b, sizeof b) == 0);
    dt_init();
    CHECK(dt_state_save(a, sizeof a) == sizeof a && memcmp(a, b, sizeof a));
    CHECK(dt_state_load(b, sizeof b) == 1);
    for (int i = 0; i < 2; i++) {
        CHECK(saves(b) && module_get_param(DSP_BPM) == 97 && module_get_param(DSP_LOADED) == 4);
        CHECK(i || ms(7000) == 0);
    }
    CHECK(loudness(15) < loudness(0) / 100);
    tap(PLAY);
    CHECK(running() && ms(1000) > 0.01f);
    return puts("PASS: state in a new process"), 0;
}

int main(int argc, char **argv) {
    if (argc != 3) return puts("usage: test_state save|load FILE"), 1;
    return argv[1][0] == 's' ? save_run(argv[2]) : load_run(argv[2]);
}
