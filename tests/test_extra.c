// SPDX-License-Identifier: AGPL-3.0-or-later
// What the machine forgets when it is switched off, the DAW project keeps:
// first set through the panel, then every setting with a value of its own.
#include "engine51.h"   // P_*, E_*
#include "hal.h"        // hal.backlight
#include "state_file.h"

// From the firmware's sequencer and engine.
extern unsigned ticks(void), indexOf(unsigned), info66(unsigned);
extern unsigned native_part(void), native_muted(unsigned), native_scene_now(void), native_scenes(void);
extern unsigned native_step_on(unsigned part, unsigned step), native_len(unsigned);
extern int module_get_param(unsigned short);
extern void module_set_param(unsigned short, int);

// Button ids, from btn_default. Menu items, from the M_ enum. Functions, from F_.
enum { STOP = 1, PLAY = 2, MENU = 9, SHIFT = 10, EXIT = 13, SEQ = 21, MUTE = 16, KEYS = 23, SCENES = 27,
       CHANCE = 30, AMP_EG = 32 };
enum { M_LIMIT = 26, M_VOICES = 27, M_RGB = 29, M_SCREEN = 43, M_SOURCE = 63, M_RECORD = 65, M_CURVE = 93 };
enum { F_PLAY = 18, F_LOCK = 32 };
enum { VALUE_ENC = 0, OSC_ENC = 1, FADER_KNOB = 1 };
enum { DSP_REPEAT = 63, DSP_HIT = 0x3116, DSP_LOADED = 0x3104, DSP_SAMPLE = 0x3130 };

static uint8_t boot[DT_STATE_BYTES], a[DT_STATE_BYTES], b[DT_STATE_BYTES];

static void tap(unsigned button) { dt_button(button, 1); dt_button(button, 0); }
static void tap_pad(unsigned pad) { dt_pad(pad, 100, 1); dt_pad(pad, 100, 0); }
static void turn(unsigned encoder, int clicks) {
    for (; clicks > 0; clicks--) dt_encoder(encoder, 1);
    for (; clicks < 0; clicks++) dt_encoder(encoder, -1);
}
// Turns one menu item and closes the menu.
static void menu(int item, int clicks, int shift) {
    static int at;
    tap(MENU);
    turn(VALUE_ENC, item - at);
    at = item;
    if (shift) dt_button(SHIFT, 1);
    turn(OSC_ENC, clicks);
    if (shift) dt_button(SHIFT, 0);
    tap(MENU);
}

static int load(const uint8_t *state) { return dt_state_load(state, DT_STATE_BYTES); }
static int save(uint8_t *state) { return dt_state_save(state, DT_STATE_BYTES) == DT_STATE_BYTES; }
// Loads b, with its checksums made right, and saves the same again.
static int accepts(void) { seal(b); return load(b) && saves(b); }

static void hit(unsigned part) { module_set_param(DSP_HIT, part | 60 << 4 | 127 << 11 | 6 << 18); }
static float loudness(unsigned part) { hit(part); float level = ms(300); ms(5000); return level; }
// Energy of the first 50 ms after parts 1..n are hit together.
static double chord(unsigned n) {
    float l[2400], r[2400];
    double sum = 0;
    for (unsigned p = 0; p < n; p++) hit(p);
    dt_render(l, r, 2400);
    for (int i = 0; i < 2400; i++) sum += l[i] * l[i] + r[i] * r[i];
    ms(5000);
    return sum;
}

static int panel(void) {
    menu(M_LIMIT, 1, 0);
    menu(M_VOICES, 1, 0);    // 16 -> 8
    menu(M_CURVE, 1, 0);
    menu(M_RGB, 2, 0);
    menu(M_SCREEN, -2, 0);   // cyan (6) -> blue (4)
    tap(CHANCE);
    dt_knob(FADER_KNOB, 0);  // parts 9-16 off
    dt_button(SHIFT, 1); tap(EXIT); dt_button(SHIFT, 0);  // lock all parts
    CHECK(save(a));
    CHECK(a[X_LIMITER] == 0 && a[X_VOICES] == 8 && a[X_CURVE] == 1 && a[X_RGB] == 2);
    CHECK(a[X_SCREEN] == 4 && a[X_CHANCE] == 0 && a[X_FADER] == 0);
    CHECK(a[X_LOCKS] == 255 && a[X_LOCKS + 1] == 255);
    CHECK(!memcmp(a, boot, EXTRA));  // none of it is in the firmware's part
    CHECK(loudness(8) < 0.001f && loudness(1) > 0.01f);

    CHECK(load(boot) && saves(boot));
    CHECK(loudness(8) > 0.01f && hal.backlight == 6);
    CHECK(load(a) && saves(a));
    CHECK(loudness(8) < 0.001f && hal.backlight == 4);
    // Locked: a step cannot be changed. That is also so for MIDI controllers.
    unsigned step = native_step_on(0, 1);
    tap_pad(1); dt_midi(0xb0, 7, 3);
    CHECK(native_step_on(0, 1) == step && saves(a));

    // A mute made while a scene plays lives in the scene, not in the pattern.
    CHECK(load(boot));
    tap(SCENES); tap_pad(2);
    tap(MUTE); tap_pad(5);
    CHECK(native_muted(5) && native_scene_now() == 2);
    CHECK(save(a) && a[X_SCENE] == 2 && a[X_SCENE_MUTES] == 1 << 5);
    CHECK(load(boot) && !native_muted(5) && native_scene_now() == 255 && saves(boot));
    CHECK(load(a) && native_muted(5) && native_scene_now() == 2 && saves(a));
    // It is still so when playback starts.
    dt_sync_start(); dt_sync_clock(); ms(10);
    CHECK(native_muted(5) && saves(a));
    dt_sync_stop(); ms(5000);

    // A mode button held during a load does not bring back the old pad mode.
    CHECK(load(boot));
    dt_button(KEYS, 1); tap_pad(0);
    CHECK(load(a));
    dt_button(KEYS, 0);
    CHECK(saves(a));

    // Record the output into a sample slot. It is saved while the DAW plays.
    CHECK(load(boot));
    menu(M_SOURCE, 2, 0);
    menu(M_RECORD, 1, 1);
    dt_sync_start();
    for (int i = 0; i < 48; i++) { dt_sync_clock(); ms(15); }
    CHECK(module_get_param(DSP_LOADED) == 1);
    CHECK(save(a) && a[X_INFO + 1] == 4096 >> 8);
    int peak = 0;
    for (int i = 0; i < 4096; i++) {
        int v = (int8_t)a[X_SAMPLES + i];
        if (v < 0) v = -v;
        if (v > peak) peak = v;
    }
    CHECK(peak > 5);
    CHECK(load(boot) && module_get_param(DSP_LOADED) == 0 && saves(boot));
    CHECK(load(a) && module_get_param(DSP_LOADED) == 1 && saves(a));

    // A capture still waiting for sound does not end up in the loaded project.
    CHECK(load(boot));
    menu(M_SOURCE, 2, 0);
    menu(M_RECORD, 1, 1);
    CHECK(load(boot));
    dt_sync_start();
    for (int i = 0; i < 48; i++) { dt_sync_clock(); ms(15); }
    CHECK(module_get_param(DSP_LOADED) == 0);
    dt_sync_stop(); ms(5000);
    return 0;
}

static int every_setting(void) {
    // A value of its own for every byte, none of them the one after boot.
    memcpy(b, boot, sizeof b);
    static const uint8_t set[][2] = {
        {X_LIMITER - EXTRA, 0}, {X_VOICES - EXTRA, 12}, {X_CHANCE - EXTRA, 0}, {X_CURVE - EXTRA, 3},
        {X_FADER - EXTRA, 77}, {X_REPEAT - EXTRA, 2}};
    for (unsigned i = 0; i < sizeof set / sizeof *set; i++) b[EXTRA + set[i][0]] = set[i][1];
    for (int i = 0; i < 192; i++) b[X_MIX + i] = i + 1;
    b[X_MIX_STORED] = 3; b[X_MIX_BLEND] = 35;
    b[X_BANKS] = 1; b[X_BANKS + 1] = 2; b[X_BANKS + 2] = 3; b[X_BANKS + 3] = 4; b[X_BANKS_STORED] = 2;
    b[X_SCENE] = 9; b[X_SCENE_MUTES] = 8; b[X_SCENE_MUTES + 1] = 16;
    b[X_LOCKS] = 0x21; b[X_LOCKS + 1] = 0x43; b[X_PART] = 6; b[X_PADS] = 4; b[X_XY] = 3;
    b[X_KNOBS] = 1; b[X_OCTAVE] = 7; b[X_KICK] = 1; b[X_RGB] = 9; b[X_SCREEN] = 5; b[X_LIGHTS] = 2;
    b[X_BUTTONS + 95] = F_LOCK; b[X_BUTTONS + EXIT] = 0;
    b[X_ROLES] = 12; b[X_ROLES + 1] = 255; b[X_ROLES + 2] = 4;
    b[X_ASSIGN] = F_LOCK; b[X_MEMORY] = 4;
    b[X_REC] = 2; b[X_SOURCE] = 1; b[X_THRESHOLD] = 13; b[X_RATE] = 3;
    static const unsigned info[4] = {4096 | 3 << 13, 0, 64 | 5 << 13, 1000};
    for (int s = 0; s < 4; s++) {
        b[X_INFO + 2 * s] = info[s]; b[X_INFO + 2 * s + 1] = info[s] >> 8;
        for (int i = 0; info[s] && i < 4096; i++) b[X_SAMPLES + 4096 * s + i] = i * (s + 3) >> 2;
    }
    CHECK(accepts());
    ms(1000);
    CHECK(saves(b));
    CHECK(native_part() == 6 && native_scenes() && native_scene_now() == 9);
    CHECK(native_muted(3) && native_muted(12) && !native_muted(0));
    CHECK(hal.backlight == 5 && module_get_param(DSP_REPEAT) == 2);
    CHECK(module_get_param(DSP_LOADED) == 13);
    for (int s = 0; s < 4; s++) CHECK(module_get_param(DSP_SAMPLE + s) == (int)info[s]);
    tap(95);  // now a lock button: anything locked -> all unlocked
    CHECK(save(a) && a[X_LOCKS] == 0 && a[X_LOCKS + 1] == 0);
    CHECK(load(boot) && saves(boot) && !native_scenes() && native_part() == 0);

    // Garbage in an empty sample slot is not kept: the next save is clean.
    memcpy(b, boot, sizeof b);
    b[X_SAMPLES] = 1;
    seal(b);
    CHECK(load(b) && saves(boot));

    // A chain plays again: patterns 3 and 5, each for its own length.
    memcpy(b, boot, sizeof b);
    b[SONG + 3] = 2; b[SONG + 4] = 2; b[SONG + 5] = 4;
    b[X_PLAY_MODE] = 2;
    CHECK(accepts() && info66(8) == 1);
    dt_sync_start(); dt_sync_clock();
    CHECK(info66(0) == 3);
    for (unsigned i = 0; i < info66(1) * 6; i++) dt_sync_clock();
    CHECK(info66(0) == 5);
    dt_sync_stop();
    CHECK(load(boot) && info66(8) == 0 && silent());

    // The engine gets the settings too. Sixteen snares: loud enough to need the
    // limiter, and only half of them with 8 voices.
    double energy[2];
    float level[2];
    memcpy(b, boot, sizeof b);
    for (int p = 0; p < 16; p++) memcpy(b + H_PARTS + P_COUNT * p, engine_defaults[E_SNARE], P_COUNT);
    for (int i = 0; i < 2; i++) {
        b[X_VOICES] = i ? 8 : 16;
        CHECK(accepts());
        energy[i] = chord(16);
    }
    CHECK(energy[1] < 0.75 * energy[0]);
    b[X_VOICES] = 16;
    for (int p = 0; p < 16; p++) b[H_PARTS + P_COUNT * p + P_LEVEL] = 255;
    for (int i = 0; i < 2; i++) {
        b[X_LIMITER] = i;
        CHECK(accepts());
        for (int p = 0; p < 16; p++) hit(p);
        level[i] = ms(300);
        ms(5000);
    }
    CHECK(level[0] > level[1] * 1.05f);
    // The kick goes through the saturator: another curve, another sound.
    memcpy(b, boot, sizeof b);
    b[H_PARTS + P_MIX] = 255;  // full drive
    for (int i = 0; i < 2; i++) {
        b[X_CURVE] = 3 * i;
        CHECK(accepts());
        energy[i] = chord(1);
    }
    CHECK(fabs(energy[1] - energy[0]) > 0.05 * energy[0]);
    // A step with 5 % chance: always played when chance is off.
    memcpy(b, boot, sizeof b);
    for (int k = 0; k < 128; k++) b[STEP1 + 16 * k] = b[STEP1 + 16 * k + 4] = 0;
    for (int k = 0; k < 32; k++) { b[STEP1 + 16 * k] = 1; b[STEP1 + 16 * k + 4] = 5; }
    for (int p = 1; p < 16; p++) for (int k = 0; k < 128; k++) b[PART1 + PART_BYTES * p + 8 + 16 * k] = 0;
    extern unsigned char native_flash[16];
    int played[2] = {0, 0};
    for (int i = 0; i < 2; i++) {
        b[X_CHANCE] = i;
        CHECK(accepts());
        dt_sync_start();
        for (int k = 0; k < 32 * 6; k++) {
            native_flash[0] = 0;
            dt_sync_clock();
            played[i] += native_flash[0] != 0;
        }
        dt_sync_stop();
    }
    CHECK(played[0] == 32 && played[1] < 10);
    CHECK(load(boot) && silent());
    return 0;
}

// Engine memory: switching an engine away and back restores its settings. It must
// not bring settings of the previous project into this one.
static int engine_memory(void) {
    unsigned first = boot[H_PARTS + P_ENGINE], tone = H_PARTS + P_TONE;
    turn(OSC_ENC, 1);
    dt_midi(0xb0, 74, 3);
    CHECK(save(a) && a[tone] == 6);
    turn(OSC_ENC, -1); turn(OSC_ENC, 1);
    CHECK(save(a) && a[tone] == 6);  // within one project it works
    turn(OSC_ENC, -1);
    CHECK(load(boot));
    turn(OSC_ENC, 1);
    CHECK(save(a) && a[tone] == engine_defaults[first + 1][P_TONE]);
    // Engine undo (SHIFT + AMP EG) must not know the other project's engine either.
    turn(OSC_ENC, 1);
    CHECK(load(boot));
    dt_button(SHIFT, 1); tap(AMP_EG); dt_button(SHIFT, 0);
    CHECK(save(a) && a[H_PARTS + P_ENGINE] == 0);
    return 0;
}

int main(void) {
    dt_init();
    CHECK(ms(7000) == 0 && save(boot));
    if (panel() || every_setting() || engine_memory()) return 1;
    puts("PASS: the plugin's own section");
    return 0;
}
