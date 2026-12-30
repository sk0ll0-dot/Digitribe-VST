// SPDX-License-Identifier: AGPL-3.0-or-later
// Stand-in for the Electribe's hardware and Freetribe's kernel. The app calls
// the usual ft_* and svc_* functions; what it registers and draws ends up here.
#ifndef HAL_H
#define HAL_H

#include <stdint.h>
#include "midi_fsm.h"
#include "svc_panel.h"

typedef struct {
    // Callbacks registered by the app.
    void (*tick)(void);                                // every ms
    void (*param_reply)(uint16_t, uint16_t, int32_t);  // module, param, value
    void (*profile)(uint32_t, uint32_t);               // DSP load, never called
    void *panel[HELD_BUTTONS_EVENT + 1];               // by t_panel_event
    t_midi_event_callback midi[EVT_MAX];               // by event_type

    // What the app shows.
    uint8_t screen[1024];
    uint8_t led[LED_COUNT];
    uint8_t backlight;                                 // red | green << 1 | blue << 2
} t_hal;

extern t_hal hal;

// One millisecond passes: clock, DSP replies, then the app's tick callback.
void hal_tick(void);

#endif
