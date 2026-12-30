// SPDX-License-Identifier: AGPL-3.0-or-later
// The panel application: menus, knobs, pads, LEDs. Provides app_init/app_run.
// Wrapped so that later code can reach its static state from this file.
#include "../firmware/cpu/src/apps/monosynth/monosynth.c"
#include "access.h"
#include "dt.h"
#include "hal.h"

// Last step of "Boot Electribe" in the menu. The machine would lose power and
// the app would ignore everything from then on; a plugin goes back home instead,
// and the editor shows the boot menu (dt_take_reboot).
static int reboot_asked;

int dt_take_reboot(void) {
    const int asked = reboot_asked;
    reboot_asked = 0;
    return asked;
}

void dev_board_power_off(void) {
    reboot_asked = 1;
    shutdown86 = 0;
    view = V_HOME;
    dev_lcd_set_backlight(screen_colour & 1, (screen_colour >> 1) & 1, (screen_colour >> 2) & 1);
    gui_dirty = 1;
}

// The part icons are part of the home screen, except on the kick's own page and
// during the splash. BACK/FORWARD use the same part_step.
void dt_select_part(unsigned part) {
    if (part > 15 || !hal.tick || view != V_HOME || splash_ticks) return;
    if (kick68 && (pp[sel][P_ENGINE] == E_KICK || pp[sel][P_ENGINE] == E_TEK)) return;
    part_step((int)part - (int)sel);
}

/*----- DAW sync and MIDI ----------------------------------------------*/

// Calls what the app registered for incoming MIDI. Before dt_init: nothing.
static void midi_event(event_type event, unsigned chan, unsigned data1, unsigned data2) {
    if (hal.midi[event]) hal.midi[event](chan, data1, data2);
}

void dt_sync_start(void) {
    sync_mode = 1;  // follow: the app ignores the clock in any other mode
    midi_event(EVT_SYS_REALTIME_SEQ_START, 0, 0, 0);
}

void dt_sync_clock(void) { midi_event(EVT_SYS_REALTIME_TIMING_CLOCK, 0, 0, 0); }

void dt_sync_stop(void) { midi_event(EVT_SYS_REALTIME_SEQ_STOP, 0, 0, 0); }

void dt_set_tempo(int bpm) {
    if (!hal.tick) return;  // not booted
    set_tempo(bpm);
    gui_dirty = 1;  // the home screen shows it
}

// The app takes the part from the selection when each message arrives, so a
// note-off after a part change would miss its voice and an ADSR note would hang.
// Remember where each note started: one bit per part.
static uint16_t held[128];

static void release(unsigned note) {
    uint8_t selected = sel;
    for (unsigned p = 0; p < 16; p++)
        if (held[note] & (1u << p)) {
            sel = p;
            midi_event(EVT_CHAN_NOTE_OFF, channel, note, 0);
        }
    held[note] = 0;
    sel = selected;
}

void dt_midi(unsigned status, unsigned data1, unsigned data2) {
    // The callbacks take chars: a big number would wrap into a valid one.
    if (status > 0xEF || data1 > 127 || data2 > 127) return;
    unsigned type = status & 0xF0;
    route67 = 2;  // "Keys": play the selected part, if the channel is the app's own
    if (type == 0x90 && data2) {
        held[data1] |= 1u << sel;
        midi_event(EVT_CHAN_NOTE_ON, channel, data1, data2);
    } else if (type == 0x80 || type == 0x90) {
        release(data1);
    } else if (type == 0xB0) {
        // All sound off / all notes off. The app ignores both.
        if (data1 == 120 || data1 == 123)
            for (unsigned n = 0; n < 128; n++) release(n);
        else
            midi_event(EVT_CHAN_CONTROL_CHANGE, channel, data1, data2);
    }
}

/*----- Project in the DAW's file --------------------------------------*/

// First one save slot of the firmware: its header sector, then the sequencer's
// blob. save_begin and save_pump (save53.h) do the work, only the card is left out.
#define BLOB_BYTES (516 * 512)
#define SLOT_BYTES (512 + BLOB_BYTES)

// Then what a save slot leaves out. All bytes, so there is no padding and the
// struct is the file format. Any change needs a new version number.
#define EXTRA_VERSION 1
typedef struct {
    uint8_t magic[8], version[4], size[4];
    // Sound
    uint8_t limiter, voices, chance, sat_curve, fader, repeat;
    uint8_t mix[2][16][6], mix_stored, mix_blend;      // Capture A and B, Mix A-B
    uint8_t mute_bank[2][2], mute_banks_stored;
    // Playing
    uint8_t play_mode, scene, scene_mutes[2];
    // Panel
    uint8_t locks[2], part, pad_mode, xy_mode, knob_page, octave, kick_view;
    uint8_t rgb_mode, screen_colour, light_mode;
    uint8_t buttons[NBTN], roles[3], assign_fn, engine_memory;
    uint8_t rec_mode, capture_source, capture_threshold, capture_rate;
    // Samples. info: length | speed << 13, 0 = empty slot
    uint8_t sample_info[4][2], samples[4][SAMPLE_BYTES];
    uint8_t crc[4];                                    // of everything before it
} t_extra;
_Static_assert(SLOT_BYTES + sizeof(t_extra) == DT_STATE_BYTES, "DT_STATE_BYTES in dt.h");

static void put16(uint8_t *p, unsigned v) { p[0] = v; p[1] = v >> 8; }

static void extra_save(t_extra *x) {
    memset(x, 0, sizeof *x);
    memcpy(x->magic, "DTVSTEXT", 8);
    put32(x->version, EXTRA_VERSION);
    put32(x->size, sizeof *x);

    x->limiter = limiter; x->voices = voices; x->chance = chance_on;
    x->sat_curve = curve68; x->fader = dsp_fader(); x->repeat = dsp_repeat();
    memcpy(x->mix, scenes68, sizeof x->mix);
    x->mix_stored = stored68; x->mix_blend = blend68;
    for (unsigned i = 0; i < 2; i++) put16(x->mute_bank[i], groups68[i]);
    x->mute_banks_stored = valid68;

    t_play play = native_get_play();
    x->play_mode = play.mode; x->scene = play.scene; put16(x->scene_mutes, play.mutes);

    put16(x->locks, lock_mask);
    x->part = sel; x->pad_mode = padmode; x->xy_mode = xy_mode; x->knob_page = edit_page;
    x->octave = octave; x->kick_view = kick68;
    x->rgb_mode = rgb_mode; x->screen_colour = screen_colour; x->light_mode = light_mode;
    memcpy(x->buttons, btn_fn, sizeof x->buttons);
    memcpy(x->roles, roles, sizeof x->roles);
    x->assign_fn = assign_fn; x->engine_memory = mem_idx;
    x->rec_mode = recmode50; x->capture_source = source65;
    x->capture_threshold = threshold65; x->capture_rate = rate71;

    for (unsigned s = 0; s < 4; s++) {
        const uint8_t *data;
        unsigned info = dsp_sample(s, &data);
        put16(x->sample_info[s], info);
        if (info) memcpy(x->samples[s], data, SAMPLE_BYTES);
    }
    put32(x->crc, crc32((const uint8_t *)x, sizeof *x - 4));
}

// Everything in the ranges the menus allow.
static bool extra_ok(const t_extra *x) {
    if (memcmp(x->magic, "DTVSTEXT", 8) || u32(x->version) != EXTRA_VERSION || u32(x->size) != sizeof *x ||
        u32(x->crc) != crc32((const uint8_t *)x, sizeof *x - 4)) return false;
    if (x->limiter > 1 || (x->voices != 8 && x->voices != 12 && x->voices != 16) || x->chance > 1 ||
        x->sat_curve > 3 || x->repeat > 3 || x->mix_stored > 3 || x->mix_blend > 100 ||
        x->mute_banks_stored > 3) return false;
    if (x->play_mode != 1 && x->play_mode != 2) return false;
    if (x->scene == 255 ? u16(x->scene_mutes) != 0 : x->scene > 15 || x->play_mode != 1) return false;
    if (x->part > 15 || x->pad_mode >= PM_COUNT || x->xy_mode > 5 || x->knob_page > 1 ||
        x->octave < 1 || x->octave > 8 || x->kick_view > 1 || x->rgb_mode > 9 ||
        x->screen_colour < 1 || x->screen_colour > 7 || x->light_mode > 3) return false;
    for (unsigned i = 0; i < NBTN; i++) if (x->buttons[i] >= F_COUNT) return false;
    // These cannot be reassigned. Without them the user would be locked out.
    if (x->buttons[BUTTON_PLAY] != F_PLAY || x->buttons[BUTTON_MENU] != F_MENU ||
        x->buttons[BUTTON_SHIFT] != F_SHIFT) return false;
    for (unsigned i = 0; i < 3; i++) if (x->roles[i] > 127 && x->roles[i] != 255) return false;
    if (!x->assign_fn || x->assign_fn >= F_COUNT || !assignable(x->assign_fn) || x->engine_memory > 4 ||
        x->rec_mode > 2 || x->capture_source > 2 || x->capture_threshold > 15 || x->capture_rate > 3) return false;
    for (unsigned s = 0; s < 4; s++) {
        unsigned info = u16(x->sample_info[s]), length = info & 8191;
        if (info && (length < 64 || length > SAMPLE_BYTES)) return false;  // the DSP would refuse it
    }
    return true;
}

// Each setting is stored and sent the way its menu item does it. Call it when the
// transport is stopped: the DSP takes no samples otherwise.
static void extra_load(const t_extra *x) {
    limiter = x->limiter;
    ft_set_module_param(0, V51_MASTER, limiter);
    voices = x->voices;
    ft_set_module_param(0, V51_MASTER, 0x200 | voices);
    if (chance_on != x->chance) chance_on = native_chance_toggle();
    curve68 = x->sat_curve;
    ft_set_module_param(0, 0x3129, curve68);
    ft_set_module_param(0, V51_MASTER, (5u << 16) | x->fader);
    ft_set_module_param(0, DT_REPEAT, x->repeat);
    memcpy(scenes68, x->mix, sizeof x->mix);
    stored68 = x->mix_stored; blend68 = x->mix_blend;
    for (unsigned i = 0; i < 2; i++) groups68[i] = u16(x->mute_bank[i]);
    valid68 = x->mute_banks_stored;

    native_set_play((t_play){x->play_mode, x->scene, u16(x->scene_mutes)});

    lock_mask = u16(x->locks);
    select_part(x->part);
    padmode = x->pad_mode;
    mode_held = 0;  // else releasing a mode button would bring back the old pad mode
    native_set_scenes(padmode == PM_SCENES);
    xy_mode = x->xy_mode; edit_page = x->knob_page;
    octave = x->octave; kick68 = x->kick_view;
    rgb_mode = x->rgb_mode; screen_colour = x->screen_colour; light_mode = x->light_mode;
    dev_lcd_set_backlight(screen_colour & 1, (screen_colour >> 1) & 1, (screen_colour >> 2) & 1);
    memcpy(btn_fn, x->buttons, sizeof x->buttons);
    memcpy(roles, x->roles, sizeof x->roles);
    assign_fn = x->assign_fn; mem_idx = x->engine_memory;
    recmode50 = x->rec_mode; source65 = x->capture_source;
    threshold65 = x->capture_threshold; rate71 = x->capture_rate;

    ft_set_module_param(0, 0x3103, 15);  // empties all slots, ends a capture
    for (unsigned s = 0; s < 4; s++) {
        unsigned info = u16(x->sample_info[s]);
        if (!info) continue;
        ft_set_module_param(0, 0x312a, info << 2 | s);
        for (unsigned i = 0; i < SAMPLE_BYTES; i += 2)
            ft_set_module_param(0, 0x3200 + i / 2, u16(x->samples[s] + i));
    }
}

size_t dt_state_save(uint8_t *out, size_t size) {
    if (size < DT_STATE_BYTES || !hal.tick) return 0;  // no tick: not booted

    // save_begin wants a stopped sequencer and a card. It only reads the project.
    unsigned playing = native_set_playing(0);
    bool was_running = running, was_recording = recording;
    running = recording = false;
    save_ready = 1;
    const char *error = save_begin(0);
    save_ready = 0;
    sv_phase = SV_IDLE;  // nothing to write to a card
    running = was_running;
    recording = was_recording;
    native_set_playing(playing);

    if (error || sv_count != BLOB_BYTES) return 0;
    memcpy(out, save_hdr, 512);
    memcpy(out + 512, buffer(), BLOB_BYTES);
    extra_save((t_extra *)(out + SLOT_BYTES));
    return DT_STATE_BYTES;
}

// Only what save_begin writes: all sections there, every value one the app can
// set. The firmware is more lenient, it also reads the slots of older versions.
static bool state_header_ok(const uint8_t *h) {
    if (!head_ok(h) || u32(h + 12) != BLOB_BYTES || h[20] < 80 || h[20] > 240) return false;
    if (h[300] != 'F' || memcmp(h + 374, "FX62", 4) || memcmp(h + 388, "EG63", 4)) return false;
    for (unsigned p = 0; p < 16; p++) {
        const uint8_t *sound = h + 22 + P_COUNT * p, *l = h + 310 + 4 * p, *synth = h + 392 + 4 * p;
        const uint8_t *trim = h + 460 + 3 * p;  // sample start, end (from the end): 6 bits each
        if (sound[P_ENGINE] >= E_COUNT || sound[P_IFX] >= IFX_N || sound[P_IFXON] > 1) return false;
        if (l[LF_DEST] >= LFO_DESTS || l[LF_WAVE] >= LFO_WAVES) return false;
        if (synth[0] > 63 || (synth[0] & 28) == 28) return false;  // filter type 7 does not exist
        if ((trim[0] & 63) + ((u16(trim) >> 6) & 63) > 63) return false;
    }
    return h[307] <= 128 && h[386] <= 240 && h[387] <= 1 &&  // echo level, duck, master on
           h[456] < 7 && h[457] < 12 && h[458] < 3 && h[459] <= 16;  // scale, key, chord, touch FX
}

// What the tick callback sends a few messages at a time, because the machine's
// link to the DSP is slow. Here it can all go now, so that nothing depends on
// audio being rendered and no edit gets into the middle of it.
static void send_all(void) {
    while (pq_head != pq_tail) pq_tick();
    set_tempo_pending = slots_pending = 0;
    set_tempo(tempo);
    slots_send();
    while (lfo_pending) lfo_tick();
    pending63 = 0;
    for (unsigned p = 0; p < 16; p++) {
        for (unsigned k = 0; k < 4; k++) send63(p, k);
        send65(p);
    }
}

int dt_state_load(const uint8_t *in, size_t size) {
    if (size != DT_STATE_BYTES || !hal.tick || !state_header_ok(in)) return 0;
    if (crc32(in + 512, BLOB_BYTES) != u32(in + 16)) return 0;
    const t_extra *extra = (const t_extra *)(in + SLOT_BYTES);
    if (!extra_ok(extra)) return 0;
    if (in[512 + 5] != 4) return 0;  // valid() would convert older versions in place

    // Both are scratch memory: the project is still untouched after valid().
    memcpy(save_hdr, in, 512);
    memcpy(buffer(), in + 512, BLOB_BYTES);
    if (!valid(BLOB_BYTES, 0) || !native_groove_ok(buffer())) return 0;

    transport(false);
    recording = false;
    ft_set_module_param(0, DT_RECORD, 0);
    // Sending the engines below ends every voice, so later note-offs and pad
    // releases must not end a new one.
    memset(held, 0, sizeof held);
    for (unsigned p = 0; p < 16; p++) held63[p].n = 0;

    // The queue holds one full set of sounds. Anything still in it is outdated.
    pq_head = pq_tail = 0;
    sv_slot = sv_sounds_only = 0;
    sv_count = BLOB_BYTES;
    sv_pos = BLOB_BYTES / 512;  // as if the last sector had just been read
    sv_phase = SV_READ;
    save_pump();
    send_all();
    extra_load(extra);
    // Engine memory and engine undo belong to the previous project.
    memset(native_mem_at, 0, sizeof native_mem_at);
    memset(prev_engine, 0, sizeof prev_engine);
    return !load_error62;
}
