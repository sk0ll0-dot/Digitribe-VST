// SPDX-License-Identifier: AGPL-3.0-or-later
// The only header the plugin includes. State, sync and control calls are
// added here as the port grows. Never call two of them at the same time.
#ifndef DT_H
#define DT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// The engine only runs at this rate; other host rates are resampled.
// (Not DT_RATE: the firmware already uses that name for a parameter.)
#define DT_SAMPLE_RATE 48000

// Boots the firmware. The firmware keeps its state in globals and boots once
// per process, so later calls do nothing and the project stays as it was.
void dt_init(void);

// Renders audio and moves the firmware's clock along with it.
void dt_render(float *left, float *right, int frames);

// Panel input, as the machine's panel processor would report it. It takes
// effect at once; the screen and sound follow in the next rendered millisecond.
// Unknown button and pad ids are ignored. Unknown knob and encoder ids edit
// chance or swing, so only send ids that exist (knobs are below 0x11).
void dt_knob(unsigned index, unsigned value);     // value 0..255
void dt_encoder(unsigned index, int direction);   // one click: +1 or -1
void dt_button(unsigned index, int down);         // ids: btn_default in monosynth.c
void dt_pad(unsigned pad, unsigned velocity, int down);  // pad 0..15, velocity 1..127

// Selects part 0..15, as a click on its icon does. Only while the screen shows the
// icons; otherwise, and for other numbers, nothing happens.
void dt_select_part(unsigned part);

// DAW transport. Start switches the app to external clock; then the host sends
// 24 clocks per quarter note and the first one plays step 1. Without a clock for
// 500 ms the transport stops by itself.
void dt_sync_start(void);
void dt_sync_clock(void);
void dt_sync_stop(void);

// The DAW's tempo, for what the engine times itself: echo, LFOs, step repeat. The
// steps follow the clocks above. Becomes the project's tempo, limited to 80..240.
void dt_set_tempo(int bpm);

// A MIDI channel message. Notes and CCs go to the selected part, whatever their
// channel; a note-off goes where its note-on went. CC 120 and 123 end all held
// notes. Anything else is ignored.
void dt_midi(unsigned status, unsigned data1, unsigned data2);

// The whole project: one save slot of the firmware (sounds, effects, tempo, all
// patterns), then what the machine forgets when it is switched off (samples,
// scene and chain play, locks, colours, button assignments...).
//
// Takes a few milliseconds: about 5 to save and 12 to load (Release build). Not for
// the audio thread. Never call them while dt_render runs; no audio needs to be
// rendered before or after.
#define DT_STATE_BYTES 281441

// Works during playback: position and transport stay as they are. Returns the
// size, 0 = failed.
size_t dt_state_save(uint8_t *out, size_t capacity);

// Returns 1 = loaded, 0 = rejected. Damaged or foreign data changes nothing.
// A load stops the transport and ends all notes: when the DAW is playing, call
// dt_sync_start again before the next clock.
int dt_state_load(const uint8_t *in, size_t size);

// The 128x64 screen: 1024 bytes, 8 rows of 128 columns, each byte 8 pixels
// tall with bit 0 at the top. A CLEAR bit is a lit pixel.
const uint8_t *dt_screen(void);

// Backlight colour of the screen: red | green << 1 | blue << 2.
unsigned dt_backlight(void);

// 1 once after "Boot Electribe" was chosen in the menu, else 0.
int dt_take_reboot(void);

// Brightness 0..255 of a panel LED (t_led_index in svc_panel.h), 0 for other ids.
#define DT_LEDS 0x58
unsigned dt_led(unsigned led);

#ifdef __cplusplus
}
#endif
#endif
