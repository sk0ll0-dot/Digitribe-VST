// SPDX-License-Identifier: AGPL-3.0-or-later
#include "dt.h"
#include "hal.h"
#include "module.h"    // DSP engine: module_init, module_process
#include "usr_main.h"  // app: app_init, app_run

#define FRAMES_PER_MS (DT_SAMPLE_RATE / 1000)

static int booted;
static int ms_frame;  // position inside the current millisecond, kept across calls

void dt_init(void) {
    if (booted) return;
    booted = 1;
    module_init();  // engine first: app_init already sends it parameters
    app_init();
}

void dt_render(float *left, float *right, int frames) {
    fract32 in[2] = {0, 0}, out[2];
    for (int i = 0; i < frames; i++) {
        if (!ms_frame) {
            hal_tick();
            app_run();
        }
        ms_frame = (ms_frame + 1) % FRAMES_PER_MS;
        module_process(in, out);
        left[i] = (float)out[0] / 2147483648.f;
        right[i] = (float)out[1] / 2147483648.f;
    }
}

_Static_assert(DT_LEDS == LED_COUNT, "DT_LEDS in dt.h");
_Static_assert(sizeof hal.screen == 1024, "dt_screen in dt.h");

const uint8_t *dt_screen(void) { return hal.screen; }

unsigned dt_backlight(void) { return hal.backlight; }

unsigned dt_led(unsigned led) { return led < LED_COUNT ? hal.led[led] : 0; }

/*----- Panel ----------------------------------------------------------*/

// Calls what the app registered, with the arguments the firmware's
// _panel_parse (svc_panel.c) would pass. Before dt_init nothing is registered.

void dt_knob(unsigned index, unsigned value) {
    void (*cb)(uint8_t, uint8_t) = (void (*)(uint8_t, uint8_t))hal.panel[KNOB_EVENT];
    if (cb && index <= UINT8_MAX) cb(index, value > 255 ? 255 : value);
}

void dt_encoder(unsigned index, int direction) {
    // A signed click in an unsigned byte: -1 arrives as 0xFF.
    void (*cb)(uint8_t, uint8_t) = (void (*)(uint8_t, uint8_t))hal.panel[ENCODER_EVENT];
    if (cb && index <= UINT8_MAX) cb(index, (uint8_t)((direction > 0) - (direction < 0)));
}

void dt_button(unsigned index, int down) {
    void (*cb)(uint8_t, bool) = (void (*)(uint8_t, bool))hal.panel[BUTTON_EVENT];
    if (cb && index <= UINT8_MAX) cb(index, down);
}

void dt_pad(unsigned pad, unsigned velocity, int down) {
    void (*cb)(uint8_t, uint8_t, bool) = (void (*)(uint8_t, uint8_t, bool))hal.panel[TRIGGER_EVENT];
    if (cb && pad <= UINT8_MAX) cb(pad, velocity > 127 ? 127 : velocity, down);
}
