// SPDX-License-Identifier: AGPL-3.0-or-later
// The ARM app runs on the fake hardware: it boots to its home screen, time
// advances with the audio, and the DSP link works in both directions.
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "dt.h"
#include "freetribe.h"
#include "gui_task.h"
#include "hal.h"

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)

// Odd block size on purpose: 1 ms must stay 48 frames across calls.
static int render_ms(int ms) {
    static float l[101], r[101];
    for (int left = ms * 48; left > 0;) {
        int n = left < 101 ? left : 101;
        dt_render(l, r, n);
        for (int i = 0; i < n; i++)
            if (!(fabsf(l[i]) <= 1.f && fabsf(r[i]) <= 1.f)) return 0;
        left -= n;
    }
    return 1;
}

static int lit(int x, int y) { return !((dt_screen()[x + 128 * (y / 8)] >> (y & 7)) & 1); }
static int lit_pixels(void) {
    int n = 0;
    for (int y = 0; y < 64; y++) for (int x = 0; x < 128; x++) n += lit(x, y);
    return n;
}
// The home screen's header is a filled bar.
static int header_bar(void) {
    for (int x = 0; x < 128; x++) if (!lit(x, 0)) return 0;
    return 1;
}

static void press(unsigned button, int down) {
    ((void (*)(uint8_t, bool))hal.panel[BUTTON_EVENT])(button, down);
    render_ms(40);
}
static void turn(unsigned encoder, int d) {
    ((void (*)(uint8_t, uint8_t))hal.panel[ENCODER_EVENT])(encoder, (uint8_t)d);
    render_ms(40);
}

static int replies, reply_value;
static void on_reply(uint16_t module, uint16_t id, int32_t value) {
    (void)module; (void)id;
    replies++;
    reply_value = value;
}

int main(void) {
    static uint8_t splash[1024], home[1024];

    dt_init();
    memcpy(splash, dt_screen(), sizeof splash);
    CHECK(render_ms(1000));
    CHECK(systick_get() == 1000);
    CHECK(lit_pixels() > 0);
    CHECK(gui_status[0]);
    CHECK(dt_led(LED_STOP) == LED_ON);
    CHECK(dt_led(LED_PLAY) == 0);
    CHECK(dt_led(100000) == 0);

    // Splash and quote last 5.8 s, then the app draws its home screen.
    CHECK(render_ms(6000));
    memcpy(home, dt_screen(), sizeof home);
    CHECK(memcmp(home, splash, sizeof home));
    CHECK(header_bar());

    // Every callback the app needs is stored.
    CHECK(hal.tick && hal.param_reply && hal.profile);
    CHECK(hal.panel[KNOB_EVENT] && hal.panel[TRIGGER_EVENT] && hal.panel[XY_PAD_EVENT]);
    CHECK(hal.midi[EVT_CHAN_NOTE_ON] && hal.midi[EVT_CHAN_NOTE_OFF] && hal.midi[EVT_CHAN_CONTROL_CHANGE]);
    CHECK(hal.midi[EVT_SYS_REALTIME_TIMING_CLOCK] && hal.midi[EVT_SYS_REALTIME_SEQ_START] &&
          hal.midi[EVT_SYS_REALTIME_SEQ_STOP] && hal.midi[EVT_SYS_REALTIME_SEQ_CONTINUE]);

    // A second init must not disturb a running app.
    dt_init();
    CHECK(systick_get() == 7000);

    // Menu, last item "Boot Electribe", SHIFT+FORWARD powers the machine off.
    // Here that must lead back to a working home screen, not a dead plugin.
    press(9, 1); press(9, 0);
    turn(0, -1);
    press(12, 1); press(12, 0);
    press(10, 1); press(12, 1); press(12, 0); press(10, 0);
    render_ms(100);
    CHECK(header_bar());
    memcpy(home, dt_screen(), sizeof home);
    turn(1, 1);  // OSC dial: next engine for the part
    CHECK(memcmp(home, dt_screen(), sizeof home));

    // A read returns the value at request time, 1 ms later.
    ft_register_dsp_callback(MSG_TYPE_MODULE, MODULE_PARAM_VALUE, (void *)on_reply);
    ft_set_module_param(0, 38, 100);  // DT_BPM
    ft_get_module_param(0, 38);
    ft_set_module_param(0, 38, 200);
    CHECK(replies == 0);
    CHECK(render_ms(1));
    CHECK(replies == 1 && reply_value == 100);

    puts("PASS: app boots");
    return 0;
}
