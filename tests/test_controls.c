// SPDX-License-Identifier: AGPL-3.0-or-later
// The dt_* panel calls reach the app: they make sound and change the screen.
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "dt.h"
#include "gui_task.h"   // gui_status: the message line, as text
#include "svc_panel.h"  // LED_PLAY, LED_STOP

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)

// Button ids, from btn_default in monosynth.c.
enum { STOP = 1, PLAY = 2, TRIGGER = 19 };
enum { VALUE_ENC = 0, OSC_ENC = 1, LEVEL_KNOB = 0 };

static float peak(int ms) {
    float l[48], r[48], max = 0;
    while (ms--) {
        dt_render(l, r, 48);
        for (int i = 0; i < 48; i++) max = fmaxf(max, fmaxf(fabsf(l[i]), fabsf(r[i])));
    }
    return max;
}

static void tap(unsigned button) {
    dt_button(button, 1);
    peak(40);
    dt_button(button, 0);
    peak(40);
}

static int said(const char *text) {
    peak(40);
    if (!strcmp(gui_status, text)) return 1;
    printf("status \"%s\", wanted \"%s\"\n", gui_status, text);
    return 0;
}

int main(void) {
    static uint8_t before[1024];

    // Before boot there is nothing to call. Must not crash.
    dt_knob(0, 0); dt_encoder(0, 1); dt_button(PLAY, 1); dt_pad(0, 100, 1);

    dt_init();
    CHECK(peak(7000) == 0);  // splash is over, nothing plays by itself

    // PLAY starts the sequencer.
    dt_button(PLAY, 1);
    dt_button(PLAY, 0);
    CHECK(peak(2000) > 0.01f);
    CHECK(dt_led(LED_PLAY) && !dt_led(LED_STOP));

    // STOP stops it, a second STOP cuts the tails.
    tap(STOP);
    tap(STOP);
    CHECK(dt_led(LED_STOP) && !dt_led(LED_PLAY));
    peak(100);
    CHECK(peak(2000) == 0);

    // The OSC dial changes the part's engine, and the screen shows it.
    peak(3000);
    memcpy(before, dt_screen(), sizeof before);
    peak(100);
    CHECK(!memcmp(before, dt_screen(), sizeof before));  // screen is at rest
    dt_encoder(OSC_ENC, 1);
    peak(40);
    CHECK(memcmp(before, dt_screen(), sizeof before));

    // Direction and knob value arrive as sent.
    dt_encoder(VALUE_ENC, 1);
    CHECK(said("BPM 175"));  // the project boots at 174
    dt_encoder(VALUE_ENC, -1);
    CHECK(said("BPM 174"));
    dt_knob(LEVEL_KNOB, 200);
    CHECK(said("Level 200"));

    // Out of range ids must not wrap around onto real controls.
    dt_button(256 + PLAY, 1); dt_button(256 + PLAY, 0);
    dt_knob(256 + LEVEL_KNOB, 10);
    dt_encoder(256 + VALUE_ENC, 1);
    dt_pad(256, 100, 1); dt_pad(256, 100, 0);
    CHECK(said("Level 200"));
    CHECK(!dt_led(LED_PLAY));

    // In trigger mode a pad plays its part. Release ends the press.
    tap(TRIGGER);
    CHECK(peak(500) == 0);
    dt_pad(0, 100, 1);
    CHECK(peak(500) > 0.01f);
    dt_pad(0, 100, 0);
    peak(40);

    puts("PASS: controls make sound");
    return 0;
}
