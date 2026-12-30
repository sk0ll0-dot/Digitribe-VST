// SPDX-License-Identifier: AGPL-3.0-or-later
// The DAW's clock drives the sequencer, and MIDI notes play the selected part.
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "dt.h"
#include "svc_panel.h"  // LED_PLAY, LED_STOP

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)

// From the firmware's sequencer (groove.c, native.c).
extern unsigned ticks(void);              // 96 per quarter since start
extern unsigned running(void);
extern unsigned indexOf(unsigned part);   // step under the playhead, 0 = step 1
extern unsigned char native_flash[16];    // non-zero for 80 ms after a part is hit
extern void ft_set_module_param(unsigned short, unsigned short, int);
extern int module_get_param(unsigned short);

enum { TRIGGER = 19 };  // button id, from btn_default in monosynth.c
enum { DSP_BPM = 38 };  // DT_BPM: echo, LFO and repeat are timed by it

// Renders any number of frames in uneven blocks and returns the peak.
static float play(long frames) {
    float l[64], r[64], max = 0;
    while (frames > 0) {
        int n = frames < 37 ? (int)frames : 37;
        dt_render(l, r, n);
        for (int i = 0; i < n; i++) max = fmaxf(max, fmaxf(fabsf(l[i]), fabsf(r[i])));
        frames -= n;
    }
    return max;
}
static float ms(int n) { return play(n * 48L); }

// Tapping a pad in trigger mode selects its part (and plays it).
static void select_part(unsigned pad) {
    dt_pad(pad, 100, 1); ms(40);
    dt_pad(pad, 100, 0); ms(5000);
}

// All sound has ended: a held ADSR note would still be there.
static int silent(void) { ms(5000); return ms(1000) == 0; }

// n host clocks, the first one now; returns after the last one's full interval.
static void clocks(int n, double bpm) {
    double spacing = DT_SAMPLE_RATE * 60.0 / (bpm * 24);
    for (int i = 0; i < n; i++) {
        dt_sync_clock();
        play(lround((i + 1) * spacing) - lround(i * spacing));
    }
}

int main(void) {
    // Before boot there is nothing to call. Must not crash.
    dt_sync_start(); dt_sync_clock(); dt_sync_stop(); dt_midi(0x90, 60, 100);
    dt_set_tempo(100);

    dt_init();
    CHECK(ms(7000) == 0);

    // The DAW's tempo reaches the engine, within the app's 80..240, and the project.
    static unsigned char state[DT_STATE_BYTES];
    static const int tempos[][2] = {{131, 131}, {0, 80}, {-5, 80}, {999, 240}, {120, 120}};
    for (int i = 0; i < 5; i++) {
        dt_set_tempo(tempos[i][0]);
        CHECK(module_get_param(DSP_BPM) == tempos[i][1]);
        CHECK(dt_state_save(state, sizeof state) && state[20] == tempos[i][1]);
    }
    // The home screen shows it.
    static unsigned char before[1024];
    ms(50);
    memcpy(before, dt_screen(), sizeof before);
    dt_set_tempo(121);
    ms(50);
    CHECK(memcmp(before, dt_screen(), sizeof before));

    // Start waits for the first clock, and that clock plays step 1.
    dt_sync_start();
    CHECK(ms(100) == 0);
    CHECK(running() && ticks() == 0 && !native_flash[0]);
    dt_sync_clock();
    CHECK(native_flash[0]);  // part 1 has a note on step 1
    CHECK(ticks() == 4 && indexOf(0) == 0);
    CHECK(ms(20) > 0.01f);
    CHECK(dt_led(LED_PLAY) && !dt_led(LED_STOP));

    // 96 clocks are 16 sixteenths of 24 ticks each, at any tempo.
    dt_sync_start();
    clocks(96, 120.5);
    CHECK(ticks() == 16 * 24);
    // The next one is the first tick of step 17.
    dt_sync_clock();
    CHECK(ticks() == 16 * 24 + 4);

    // Stop: clocks no longer move anything and the sound dies away.
    dt_sync_start();
    clocks(30, 120.5);
    CHECK(indexOf(0) == 5);  // 30 clocks = 5 steps
    dt_sync_stop();
    CHECK(!running());
    unsigned at = ticks();
    clocks(48, 120.5);
    CHECK(ticks() == at);
    ms(5000);
    CHECK(ms(1000) == 0);
    CHECK(dt_led(LED_STOP) && !dt_led(LED_PLAY));

    // Start again: from step 1, not from where it stopped.
    dt_sync_start();
    CHECK(ticks() == 0);
    dt_sync_clock();
    CHECK(ticks() == 4 && indexOf(0) == 0 && native_flash[0]);

    // Start while running (the DAW jumped) restarts too.
    clocks(30, 120.5);
    dt_sync_start();
    dt_sync_clock();
    CHECK(ticks() == 4 && indexOf(0) == 0);

    // The host goes quiet without a stop: the transport stops after 500 ms.
    ms(400);
    CHECK(running());
    ms(200);
    CHECK(!running());
    CHECK(dt_led(LED_STOP) && !dt_led(LED_PLAY));
    dt_sync_start();
    dt_sync_clock();
    CHECK(running() && ticks() == 4);
    dt_sync_stop();
    ms(5000);

    // A note on any channel plays the selected part.
    CHECK(ms(100) == 0);
    dt_midi(0x95, 60, 100);
    CHECK(native_flash[0]);
    CHECK(ms(500) > 0.01f);
    dt_midi(0x85, 60, 64);
    ms(5000);

    // Note off, velocity 0 and bad bytes trigger nothing.
    dt_midi(0x90, 60, 0);
    dt_midi(0x80, 60, 64);
    dt_midi(0x90, 256 + 60, 100);
    dt_midi(0x90, 60, 256 + 100);
    dt_midi(0x190, 60, 100);
    dt_midi(0xf8, 0, 0);
    CHECK(!native_flash[0] && ms(500) == 0);

    // Select part 4 with its pad (trigger mode): notes follow the selection.
    dt_button(TRIGGER, 1); ms(40); dt_button(TRIGGER, 0); ms(40);
    select_part(3);
    dt_midi(0x90, 60, 100);
    CHECK(native_flash[3] && !native_flash[0]);
    CHECK(ms(500) > 0.01f);
    dt_midi(0x80, 60, 0);
    ms(5000);

    // So do controllers: CC 7 is the part's level (0 is very quiet, not mute).
    float level[2];
    for (int i = 0; i < 2; i++) {
        dt_midi(0xb2, 7, i ? 0 : 127);
        ms(5000);
        dt_midi(0x90, 60, 100);
        level[i] = ms(500);
        dt_midi(0x80, 60, 0);
        ms(5000);
    }
    CHECK(level[1] < level[0] / 100);

    // ADSR on parts 1 and 4: a note sounds for as long as it is held.
    ft_set_module_param(0, 0x3122, (0 << 12) | 32);
    ft_set_module_param(0, 0x3122, (3 << 12) | 32);

    // The note-off reaches the part the note started on, not the selected one.
    for (int off = 0; off < 2; off++) {
        select_part(0);
        dt_midi(0x90, 62, 100);
        ms(5000);
        CHECK(ms(100) > 0.01f);
        select_part(3);
        if (off) dt_midi(0x90, 62, 0); else dt_midi(0x80, 62, 0);
        CHECK(silent());
    }
    // The selection is left alone.
    dt_midi(0x90, 62, 100);
    CHECK(native_flash[3] && !native_flash[0]);
    dt_midi(0x80, 62, 0);
    CHECK(silent());

    // Held on two parts, one note-off ends both. CC 120 and 123 end every held note.
    static const unsigned end[3][3] = {{0x80, 62, 0}, {0xb7, 120, 0}, {0xb7, 123, 0}};
    for (int i = 0; i < 3; i++) {
        select_part(0);
        dt_midi(0x90, 62, 100);
        select_part(3);
        dt_midi(0x90, 62, 100);
        if (i) dt_midi(0x90, 67, 100);  // a second note number
        ms(1000);
        CHECK(ms(100) > 0.01f);
        dt_midi(end[i][0], end[i][1], end[i][2]);
        CHECK(silent());
    }

    puts("PASS: DAW clock and MIDI");
    return 0;
}
