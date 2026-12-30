// SPDX-License-Identifier: AGPL-3.0-or-later
// Digitribe 54 panel application for the Electribe 2 Sampler, on Freetribe
// (bangcorrupt, AGPL-3.0). Sixteen parts, ten engines, visible menu, FX page,
// part grid, pad colours, edit lock, engine memory, save slots on the SD card,
// assignable buttons and shortcuts. RAM-only build: flash is never written.
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#include "freetribe.h"
#include "ft_error.h"
#include "svc_dsp.h"
#include "svc_panel.h"
#include "gui_task.h"
#include "engine51.h"
#include "per_gpio.h"
#include "dev_board.h"

// Legacy DSP parameter map, shared with the DSP module.
typedef enum {
    PARAM_RETRIGGER = 36,
    DT_RUN, DT_BPM, DT_MASK, DT_LEN = DT_MASK + 16,
    DT_WAVE = DT_LEN + 4, DT_RATE, DT_DEPTH, DT_RING, DT_REPEAT, DT_FX,
    DT_GAIN=DT_FX+14, DT_PAN=DT_GAIN+2, DT_VOICE=DT_PAN+2, DT_OP=DT_VOICE+32, DT_EXTRA=DT_OP+8, DT_BUS=DT_EXTRA+16, DT_DEST=DT_BUS+8, DT_INPUT=DT_DEST+4,
    DT_SAVE,DT_LAUNCH,DT_APPEND,DT_CLEAR,DT_LIVE,DT_TOGGLE,
    DT_SCOPE,DT_ERASE,DT_RECORD,DT_MIX,DT_TYPE,PARAM_COUNT
} e_param;

#define KNOB_LEVEL 0x00
#define KNOB_PITCH 0x02
#define KNOB_RES 0x03
#define KNOB_EG 0x04
#define KNOB_MOD_DEPTH 0x05
#define KNOB_ATTACK 0x06
#define KNOB_DECAY 0x08
#define KNOB_MOD_SPEED 0x0a
#define ENCODER_OSC 0x01
#define ENCODER_CUTOFF 0x02
#define ENCODER_MOD 0x03
#define BUTTON_PLAY 0x02
#define BUTTON_MENU 0x09
#define BUTTON_SHIFT 0x0a
#define BUTTON_EXIT 0x0d
#define BUTTON_LPF 0x12
#define BUTTON_HPF 0x14
#define BUTTON_BPF 0x16
#define BUTTON_AMP_EG 0x20

// Button functions. Known IDs are defaults, the rest come from Setup.
enum { F_NONE, F_REC, F_STOP, F_IFX, F_MFX, F_HOLD, F_EXIT, F_LEFT, F_RIGHT, F_TAP,
       F_TRIG, F_SEQ, F_KEYS, F_MUTE, F_ERASE, F_PATSET, F_JUMP, F_WRITE,
       F_PLAY, F_MENU, F_SHIFT, F_LPF, F_HPF, F_BPF, F_AMPEG,
       F_UNMUTE, F_SOLO, F_FXPAGE, F_LIGHTS, F_PREV, F_NEXT, F_UNDO, F_LOCK, F_SAVE, F_LOAD, F_PAGE1, F_PAGE2,
       F_SLOT_IFX, F_SLOT_DLY, F_CHANCE, F_SLOT_DRV, F_NOTE_DN, F_NOTE_UP, F_FXTYPE, F_COUNT };
static const char *const fn_names[F_COUNT] = {"-", "REC", "STOP", "INSERT FX", "MASTER FX", "MFX HOLD",
    "EXIT", "BACK", "FORWARD", "TAP", "TRIGGER", "SEQUENCER", "KEYBOARD", "PART MUTE", "PART ERASE",
    "PATTERNSET", "STEP JUMP", "WRITE", "PLAY", "MENU", "SHIFT", "LPF", "HPF", "BPF", "AMP EG",
    "UNMUTE ALL", "SOLO", "FX PAGE", "LIGHTS", "PREV PART", "NEXT PART", "ENG UNDO", "LOCK", "SAVE", "LOAD",
    "PAGE -", "PAGE +", "FX INSERT", "FX ECHO", "CHANCE ON", "-", "NOTE -", "NOTE +", "FX TYPE"};
#define ROLE_PAN 0
#define ROLE_WET 1
#define ROLE_VALUE 2
#define NBTN 96
static uint8_t btn_fn[NBTN];
static uint8_t roles[3] = {9, 1, 0};      // Pan 9 still assumed; IFX EDIT 1 and VALUE 0 measured
static const uint8_t role_default[3] = {9, 1, 0};
// Button ids measured on the owner's E2S with MENU > Setup ctrls (bindings51.json).
static const uint8_t btn_default[34] = {
    [0] = F_REC, [1] = F_STOP, [2] = F_PLAY, [3] = F_TAP, [4] = F_NOTE_DN, [5] = F_NOTE_UP, [6] = F_MFX, [7] = F_HOLD, [8] = F_LEFT,
    [9] = F_MENU, [10] = F_SHIFT, [11] = F_PAGE1, [12] = F_RIGHT, [13] = F_EXIT, [14] = F_WRITE, [15] = F_PAGE2, [16] = F_MUTE,
    [17] = F_ERASE, [18] = F_LPF, [19] = F_TRIG, [20] = F_HPF, [21] = F_SEQ, [22] = F_BPF,
    [23] = F_KEYS, [25] = F_JUMP, [27] = F_PATSET, [28] = F_SLOT_IFX, [29] = F_SLOT_DLY, [30] = F_CHANCE,
    [31] = F_FXTYPE, [32] = F_AMPEG, [33] = F_IFX};
static unsigned learned50;

enum { V_HOME, V_MENU, V_SETUP, V_DEV, V_FX, V_SAVE, V_ASSIGN, V_HELP, V_POWER, V_LOG62, V_RETURN };
enum { PM_STEPS, PM_PARTS, PM_KEYS, PM_MUTE, PM_SCENES, PM_COUNT };
static uint8_t view = V_HOME, padmode, sel, edit_page, xy_mode = 1, menu_at;
static uint8_t pp[16][P_COUNT];
static bool running, recording, g_shift_held, g_menu_held, menu_used, developer;
static uint8_t rec_id = 0, scope, input_mode, recmode50 = 1, xy_hold, master_on = 1, limiter = 1;
static uint8_t base_color, pad_color, target;
static unsigned base_pending, pad_pending, menu_down_at, octave = 4;
static unsigned native_enabled = 1;
static unsigned peak_view, clip_view;
static uint8_t keys_down;
// 53 state
static uint16_t lock_mask;                 // parts protected from edits
static bool lock_bypass;                   // internal changes (load) ignore the lock
static uint8_t light_mode, rgb_mode, mem_idx = 2, voices = 16, busv[8] = {0, 100, 164, 80, 0, 0, 255, 0}, duck_amt = 128, fxtype_held, fxtype_used, assign_fn = F_UNMUTE;
static uint8_t prev_engine[16], fx_at, help_at, save_mode, save_sel = 255, mode_held, mode_prev, mode_used;
// 56: FX slots per part (bit = part): delay send, room send, master drive/tone. Master dry/wet.
static uint16_t fx_slot[3] = {0, 0, 0xffff};   // 61r2: Echo starts off per part (levels now audible when on)
static uint8_t mfx_mix = 128;
// 56: one LFO per part: destination, rate, depth, wave. Depth 0 = off.
enum { LF_DEST, LF_RATE, LF_DEPTH, LF_WAVE };
#define LFO_DESTS 11
#define LFO_WAVES 8
static uint8_t lfo[16][4];
static const uint8_t lfo_default[4] = {2, 100, 0, 0};       // Tone, medium rate, off, sine
static const char *const lfo_dest_names[LFO_DESTS] = {"Off", "Pitch", "Tone", "Level", "Pan", "Reso", "Shape", "Decay", "Send", "IFX mix", "Lead PWM"};
static const char *const lfo_wave_names[LFO_WAVES] = {"Sine", "Tri", "Square", "Saw", "Random", "Rise", "Stairs", "Beat sine"};
static uint8_t step_held = 255;
static uint8_t chance_on = 1;   // 60: mirror of the sequencer chance switch (button 30, Menu > Chance)
static const uint8_t pad_shades = 0;   // 57: pad shades removed, pads on/off as in 55
static uint8_t screen_colour = 6;      // backlight pins R|G|B (59: cyan at boot, owner request)
static const char *const screen_names[8] = {"Off", "Red", "Green", "Yellow", "Blue", "Purple", "Cyan", "Boot"};
static unsigned lfo_pending;
static void lfo_send(unsigned part, unsigned f);            // 56: step pad held in step mode (index 0..63)
static const char *const slot_names[2] = {"Insert", "Echo"};   // 60: two effects per part
static const uint32_t mem_ms[5] = {0, 60000, 300000, 1800000, 0};
static const char *const mem_names[5] = {"Off", "1 min", "5 min", "30 min", "Always"};
static const char *const light_names[4] = {"All", "Pads", "Panel", "Off"};
static const char *const rgb_names[10] = {"Engine", "Off", "Red", "Green", "Yellow", "Blue", "Purple", "Cyan", "White", "Beat"};
extern unsigned char native_mem[16][16][16];
extern unsigned native_mem_at[16][16];
#define SAVE_SLOTS 16
#define SLOT_SECTORS 520u
#define SAVE_BYTES (SAVE_SLOTS * SLOT_SECTORS * 512u)

#include "splash.h"
static volatile uint16_t splash_ticks = 5800;

extern int native_init(void);
extern void native_transport(unsigned);
extern unsigned native_step(unsigned), native_pad(unsigned, unsigned, unsigned);
extern unsigned native_part_shift(int d);   // 61r2
extern unsigned native_step_note(unsigned, unsigned), native_set_note(unsigned, unsigned), native_part_note(unsigned), native_lead_note(unsigned);   // 61
static void note_name(char *o, unsigned n) {   // 61: MIDI note -> "C4", "F#2" (60 = C4)
    static const char nm[] = "C C#D D#E F F#G G#A A#B ";
    unsigned k = n % 12, oc = n / 12;
    *o++ = nm[2 * k]; if (nm[2 * k + 1] != ' ') *o++ = '#';
    if (oc == 0) { *o++ = '-'; *o++ = '1'; } else *o++ = '0' + (oc - 1) % 10;
    *o = 0;
}
extern unsigned native_note(unsigned, unsigned);
extern void native_length(unsigned);
extern unsigned native_part(void), native_page(void), native_step_on(unsigned, unsigned);
extern unsigned native_len(unsigned), native_playhead(unsigned), native_muted(unsigned);
extern void native_select(unsigned), native_set_page(unsigned), native_mute(unsigned), native_erase(unsigned);
extern unsigned native_scenes(void), native_scene_now(void), native_scene_next(void);
extern void native_set_scenes(unsigned), native_scene(unsigned);
extern unsigned char native_flash[16];

#include "stress.h"
static void number(char *out, unsigned v);
#include "diag62.h"
#include "session.h"
static void bus_set(unsigned,unsigned);
static void master50(unsigned);
static unsigned effect64,active64,touch64,ramMask64,ram64[3];
static const char *const names64[]={"Off","LP sweep","HP sweep","BP sweep","Roll 16","Roll 32","Triplet","Tape stop","Pitch dn","Stutter","Freeze","Crush","Room","Throw","Pump","Riser","Ring"};
static void off64(void){
    if(active64)ft_set_module_param(0,0x3123,0);
    active64=0;
}
static void read64(void){
    ramMask64=0;
    for(unsigned k=0;k<3;k++)ft_get_module_param(0,0x3124+k);
}
#include "keys63.h"
#include "save53.h"
#include "update55.h"

static const char *const engine_names[E_COUNT] = {"KICK", "SNARE", "HAT", "CLAP", "BASS", "LEAD", "PLUCK", "SAMPLE", "ACID", "STAB", "DRONE", "TEK", "HOOVER"};
static const uint8_t icons[E_COUNT][8] = {
    {0x3c, 0x42, 0x81, 0x99, 0x99, 0x81, 0x42, 0x3c},  // kick: drum head
    {0x7e, 0x81, 0x7e, 0x42, 0x42, 0x7e, 0x55, 0xaa},  // snare: shell and wires
    {0x18, 0x7e, 0xff, 0x18, 0x18, 0x7e, 0xff, 0x18},  // hat: two cymbals
    {0x92, 0x54, 0x38, 0xfe, 0x38, 0x54, 0x92, 0x00},  // clap: burst
    {0x00, 0x60, 0x90, 0x91, 0x09, 0x06, 0x00, 0xff},  // bass: low sine
    {0x11, 0x33, 0x55, 0x99, 0x11, 0x11, 0x00, 0xff},  // lead: saw
    {0x7e, 0xff, 0xff, 0x7e, 0x3c, 0x18, 0x18, 0x00},  // pluck: plectrum
    {0x08, 0x2a, 0xaa, 0xff, 0xaa, 0x2a, 0x08, 0x00},  // sample: waveform
    {0x00, 0x08, 0x18, 0x28, 0x48, 0x88, 0x00, 0xff},  // acid: rising saw
    {0xdb, 0xdb, 0xdb, 0x00, 0xdb, 0xdb, 0xdb, 0x00},  // stab: chord blocks
    {0x00, 0x00, 0x66, 0x99, 0x00, 0x66, 0x99, 0x00},  // drone: long waves
    {0x3c, 0x7e, 0xdb, 0xff, 0xff, 0xdb, 0x7e, 0x3c},  // tek: driven drum
    {0x80, 0x40, 0x20, 0x1f, 0x10, 0x10, 0x10, 0xff},  // hoover: pitch scoop
};
static const uint8_t lock_icon[8] = {0x18, 0x24, 0x24, 0x7e, 0x7e, 0x66, 0x7e, 0x00};
#define IFX_N 24   // 61r2: 7 = saturator
static const char *const ifx_names[IFX_N] = {"Off", "Clip", "Fold", "Crush", "LowP", "HighP", "Rect", "Satur","Lfo LP","Lfo HP","Lfo BP","Notch","Comp","Ring","Decim","Low EQ","High EQ","Attack","Tube","Fuzz","OctFuzz","Chorus","Flanger","Phaser"};
// 61r2: button 31 order, saturator first (it is what most parts want).
static const uint8_t ifx_cycle[IFX_N] = {0,7,1,2,3,4,5,6,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23};
static const char *const pad_names[PM_COUNT] = {"Steps", "Parts", "Keys", "Mute", "Scenes"};
static const char *const xy_names[6] = {"Off", "Space", "Drive", "Part", "Keys","MFX"};

/*----- Parameters ----------------------------------------------------*/

static unsigned set_tempo_pending, slots_pending;
// Part messages keep their order. Bulk changes (engine restore, load) go through
// this queue at 4 per tick: the DSP SPI ring holds only about 23 messages.
static uint16_t pq[256] __attribute__((section(".dtbank")));
static uint8_t pq_head, pq_tail;
static void part_msg(unsigned part, unsigned k, unsigned value) {
    uint16_t m = (part << 12) | (k << 8) | value;
    if (pq_head == pq_tail) { ft_set_module_param(0, V51_PARAM, m); return; }
    pq[pq_tail++] = m;
}
static void part_queue(unsigned part, unsigned k, unsigned value) {
    if ((uint8_t)(pq_tail + 1) == pq_head) return;
    pq[pq_tail++] = (part << 12) | (k << 8) | value;
}
static void pq_tick(void) {
    for (unsigned n = 0; n < 4 && pq_head != pq_tail; n++) ft_set_module_param(0, V51_PARAM, pq[pq_head++]);
}

static bool part_locked(unsigned part) {
    if (lock_bypass || !((lock_mask >> part) & 1)) return false;
    gui_post("Locked: SHIFT+EXIT");
    return true;
}

// Engine change. The old engine's settings are remembered per part; switching
// back within the Engine memory time brings them back instead of the defaults.
static bool eng_restored;
static void engine_post(unsigned part) {
    char m[22];
    strcpy(m, engine_names[pp[part][P_ENGINE]]);
    if (eng_restored) strcat(m, ": edits back");
    gui_post(m);
}
static void engine_switch(unsigned part, unsigned e) {
    if (e >= E_COUNT || e == pp[part][P_ENGINE]) return;
    unsigned old = pp[part][P_ENGINE], now = systick_get() | 1, at = native_mem_at[part][e];
    memcpy(native_mem[part][old], pp[part], P_COUNT);
    native_mem_at[part][old] = now;
    prev_engine[part] = old;
    eng_restored = false;
    bool keep = mem_idx && at && (mem_idx == 4 || now - at < mem_ms[mem_idx]);
    pp[part][P_ENGINE] = e;
    part_queue(part, P_ENGINE, e);
    for (unsigned j = P_PITCH; j < P_COUNT; j++) {
        pp[part][j] = keep ? native_mem[part][e][j] : engine_defaults[e][j];
        if (keep) part_queue(part, j, pp[part][j]);
    }
    eng_restored = keep;
    gui_dirty = 1;
}

static void part_set(unsigned part, unsigned k, unsigned value) {
    if (part > 15 || k >= P_COUNT || value > 255 || part_locked(part)) return;
    if (k == P_ENGINE) { if (value < E_COUNT) engine_switch(part, value); return; }
    pp[part][k] = value;
    part_msg(part, k, value);
    gui_dirty = 1;
}

// After a load: send every part's engine and settings through the queue.
static void sound_apply(void) {
    for (unsigned p = 0; p < 16; p++) {
        if (pp[p][P_ENGINE] >= E_COUNT) pp[p][P_ENGINE] = 0;
        if (pp[p][P_IFX] >= IFX_N) pp[p][P_IFX] = 0;
        for (unsigned k = 0; k < P_COUNT; k++) part_queue(p, k, pp[p][k]);
    }
    set_tempo_pending = 1; slots_pending = 1; lfo_pending = 0xffff;
    gui_dirty = 1;
}

static void slots_send(void) {
    if (mfx_mix > 128) mfx_mix = 128;   // 59: older saves
    fx_slot[1] = fx_slot[0]; fx_slot[2] = 0xffff;   // 60: room follows delay (Echo), drive always on
    for (unsigned s = 0; s < 3; s++) ft_set_module_param(0, V51_MASTER, ((s + 1) << 16) | fx_slot[s]);
    ft_set_module_param(0, V51_MASTER, 0x300 | mfx_mix);
}
static void lfo_send(unsigned part, unsigned f) { ft_set_module_param(0, V51_MASTER, (4u << 16) | (part << 12) | (f << 8) | lfo[part][f]); }
static void lfo_tick(void) {               // 4 messages per tick, like the part queue
    for (unsigned p = 0; p < 16; p++) if ((lfo_pending >> p) & 1) {
        for (unsigned f = 0; f < 4; f++) lfo_send(p, f);
        lfo_pending &= ~(1u << p); return;
    }
}
static unsigned slot_on(unsigned part, unsigned s) {
    return s ? (fx_slot[s - 1] >> part) & 1 : pp[part][P_IFXON] && pp[part][P_IFX];
}
extern unsigned native_swing(void);
extern void native_set_swing(unsigned);
extern void dev_lcd_set_backlight(bool, bool, bool);
extern unsigned native_cond93(unsigned, int), native_step_cond93(unsigned, unsigned); extern void native_fill93(unsigned);
// 93: trig condition name: always, FILL ... !LAST, A:B
static void cond_name93(unsigned c, char *o) {
    static const char n[] = "FILL\0!FILL\0PRE\0!PRE\0NEI\0!NEI\0" "1ST\0!1ST\0LAST\0!LAST";
    if (!c) { strcpy(o, "always"); return; }
    if (c < 11) { const char *p = n; while (--c) p += strlen(p) + 1; strcpy(o, p); return; }
    unsigned a = c - 11, b = 2;
    while (a >= b) { a -= b; b++; }
    number(o, a + 1); strcat(o, ":"); number(o + strlen(o), b);
}
static unsigned fill93;
extern unsigned native_chance(unsigned, int), native_step_prob(unsigned, unsigned), native_set_chance(unsigned, unsigned, unsigned), native_chance_toggle(void);
static void swing_set(unsigned v) { native_set_swing(v > 8 ? 8 : v); gui_post_param("Swing ", native_swing()); }
static bool part_locked(unsigned part);
static void lfo_set(unsigned f, unsigned v) {
    if (part_locked(sel)) return;
    lfo[sel][f] = v; lfo_send(sel, f);
    char m[22];
    if (f == LF_DEST) { strcpy(m, "LFO > "); strcat(m, lfo_dest_names[v]); gui_post(m); }
    else if (f == LF_WAVE) { strcpy(m, "LFO wave "); strcat(m, lfo_wave_names[v]); gui_post(m); }
    else gui_post_param(f == LF_RATE ? "LFO rate " : "LFO depth ", v);
    gui_dirty = 1;
}
static void mfx_set(unsigned v) { mfx_mix = v > 128 ? 128 : v;   // 59: echo level only adds, the dry sound stays full
    ft_set_module_param(0, V51_MASTER, 0x300 | mfx_mix); }
static void bus_set(unsigned k, unsigned v) { busv[k & 7] = v; ft_set_module_param(0, DT_BUS + (k & 7), v); }

static void master50(unsigned on) {
    master_on = !!on;if(!on)off64();
    ft_set_module_param(0, 0x3114, on ? 0 : 16);
    gui_post(on ? "Master FX on" : "Master FX off");
}

static void number(char *out, unsigned v);
// 56: FX slot buttons. Toggle slot s on the selected part; SHIFT sets every part like it.
static void part_set(unsigned part, unsigned k, unsigned value);
static void pct(char *out, unsigned v, unsigned full);
// 61r2: "P3 Satur 47%" (insert type + amount) or "P3 Insert off".
static void fx_post(void) {
    char m[22] = "P"; number(m + 1, sel + 1);
    if (!pp[sel][P_IFX] || !pp[sel][P_IFXON]) strcat(m, " Insert off");
    else { strcat(m, " "); strcat(m, ifx_names[pp[sel][P_IFX]]); strcat(m, " "); pct(m + strlen(m), pp[sel][P_MIX], 255); }
    gui_post(m); gui_dirty = 1;
}
static void slot_toggle(unsigned s, unsigned all) {
    unsigned on = !slot_on(sel, s);
    char m[22];
    for (unsigned p = all ? 0 : sel; p < (all ? 16u : sel + 1u); p++) {
        if (part_locked(p)) continue;
        if (!s) {
            if (on && !pp[p][P_IFX]) part_set(p, P_IFX, 7);   // 61r2: saturator
            part_set(p, P_IFXON, on);
        } else {
            fx_slot[0] = fx_slot[1] = on ? fx_slot[0] | (1u << p) : fx_slot[0] & ~(1u << p);   // 60: Echo = delay + room
            if (on && pp[p][P_SEND] < 60) part_set(p, P_SEND, 100);   // 61r2: a dry part gets a send, so Echo is heard
        }
    }
    if (s) { ft_set_module_param(0, V51_MASTER, (1 << 16) | fx_slot[0]); ft_set_module_param(0, V51_MASTER, (2 << 16) | fx_slot[1]); }
    if (all) strcpy(m, "All "); else { m[0] = 'P'; number(m + 1, sel + 1); strcat(m, " "); }
    strcat(m, slot_names[s]); strcat(m, on ? " on" : " off");
    gui_post(m);
    gui_dirty = 1;
}

static void select_part(unsigned p) {
    sel = p & 15; target = sel & 3;
    native_select(sel);
    gui_dirty = 1;
}

static void audition(unsigned part, unsigned note, unsigned vel) {
    if (!vel) vel = 100;
    if (vel > 127) vel = 127;
    ft_set_module_param(0, V51_HIT, (part & 15) | ((note & 127) << 4) | (vel << 11) | (6u << 18));
    native_flash[part & 15] = 80;
}

static void set_tempo(int t) {
    tempo = t < 80 ? 80 : t > 240 ? 240 : t;
    ft_set_module_param(0, DT_BPM, tempo);
}

static void transport(bool run) {
    if (run == running) return;
    running = run;
    record62(12,0,run,recording);
    if (sync_mode == 2) {
        clock_acc = 0; phase67=0;rt67(run ? 0xfa : 0xfc);
        if (run&&!native_enabled)rt67(0xf8);
    }
    if(!run)panic67();
    if (native_enabled) native_transport(run); else ft_set_module_param(0, DT_RUN, run);
    gui_dirty = 1;
}

static void number(char *out, unsigned v);
// 59: value as a percentage
static void pct(char *out, unsigned v, unsigned full) { number(out, (v * 100 + full / 2) / full); strcat(out, "%"); }
// 59: "P3 echo send 45%"
static void post_pct(const char *what, unsigned v, unsigned full) {
    char m[24]; m[0] = 'P'; number(m + 1, sel + 1); strcat(m, what); pct(m + strlen(m), v, full); gui_post(m);
}
// 59: A/B crossfader (IFX EDIT knob): parts 1-8 = A, 9-16 = B, centre = both full.
static void xfade_set(unsigned v) {
    char m[24];
    ft_set_module_param(0, V51_MASTER, (5u << 16) | v);
    strcpy(m, "Fader A"); pct(m + 7, v <= 128 ? 127 : 255 - v, 127); strcat(m, " B"); pct(m + strlen(m), v >= 128 ? 128 : v, 128);
    gui_post(m);
}
static void number(char *out, unsigned v) {
    char d[6]; unsigned k = 0;
    do { d[k++] = '0' + v % 10; v /= 10; } while (v && k < 5);
    while (k) *out++ = d[--k];
    *out = 0;
}

/*----- Menu ----------------------------------------------------------*/

enum { M_PART, M_ENGINE, M_LEVEL, M_PAN, M_TONE, M_RES, M_SHAPE, M_DECAY, M_SEND, M_LDEST, M_LWAVE, M_LRATE, M_LDEPTH,
       M_ERATE, M_EDEPTH, M_IFX, M_MIX, M_IFXON,
       M_FX, M_MUTE, M_LOCK, M_SAVE, M_LOAD, M_PADS, M_XY, M_MASTER, M_LIMIT, M_VOICES, M_MEM, M_RGB,
       M_LIGHTS, M_AFN, M_ASSIGN, M_HELP, M_TEMPO, M_LENGTH, M_PEAK, M_METER, M_SETUP, M_CHANNEL,
       M_SYNC, M_CHANCE, M_POWER, M_SCREEN, M_DEV, M_LOG62, M_POLY63, M_FILTER63, M_AMP63, M_SUS63, M_REL63, M_EG63, M_SCALE63, M_ROOT63, M_CHORD63, M_TYPE64, M_START65, M_END65, M_POINT65, M_CHOP65, M_REV65, M_LOOP65, M_SLOT65, M_SOURCE65, M_THRESHOLD65, M_RECORD65, M_PAT66, M_LEN66, M_STEP66, M_COPY66, M_PASTE66, M_UNDO66, M_REP66, M_ADD66, M_PLAY66, M_LANE66, M_CLEAR66, M_KIND66, M_IN67, M_OUT67, M_SW68, M_HUM68, M_HITS68, M_EU68, M_FILL68, M_MELO68, M_A68, M_B68, M_BLEND68, M_G168, M_G268, M_DROP68, M_KICK68, M_SAT68, M_RESCUE68, M_SLOT69, M_READ69, M_WRITE69, M_BANK70, M_LOAD70, M_RATE71, M_TAKE72, M_CLEAN72, M_SAVE72, M_LOAD72, M_PCM73, M_MOTION75, M_LOCK75, M_KIT81, M_TEST88, M_RETURN, M_COUNT };
static const char *const menu_labels[M_COUNT] = {
    "Part", "Engine", "Level", "Pan", "Tone", "Resonance", "Shape", "Decay", "Send", "LFO target", "LFO wave",
    "LFO rate", "LFO depth", "Engine mod", "Engine amt", "Insert FX",
    "IFX mix", "IFX on", "FX page", "Mute", "Lock", "Save", "Load", "Pad mode", "XY pad", "Master FX",
    "Limiter", "Voices", "Eng memory", "RGB light", "Lights", "Assign fn", "Assign btn", "Shortcuts",
    "Tempo", "Length", "Out peak", "DSP load", "Setup ctrls", "MIDI ch", "Sync", "Chance", "Power", "Screen colour", "Developer", "USB logs", "Poly", "Filter", "Amp EG", "Sustain", "Release", "Filter EG", "Scale", "Key", "Chord", "Touch FX","Start /64","End /64","Loop offset","Slices","Reverse","Loop","PCM slot","Record from","Threshold","Capture","Pattern","Pattern len","Step index","Copy","Paste","Undo","Repeats","Chain +/-","Chain play","Lane","Clear lane","Copy type","MIDI in","Note out","Part swing","Humanise","Pulses","Euclidean","Random fill","Melody","Capture A","Capture B","Mix A-B","Mute bank 1","Mute bank 2","Drop","Kick view","Sat curve","Rescue 16","Library slot","Load pattern","Save pattern","Bank sample","Load sample","Capture rate","Take slot","Take edit","Save take","Load take","Step PCM","Step motion","Step lock","Kit hit","Self test","Boot Electribe"};
static const uint8_t menu_param[9] = {255, 255, P_LEVEL, P_PAN, P_TONE, P_RES, P_SHAPE, P_DECAY, P_SEND};

static void open_view(unsigned v);

extern unsigned launch75(unsigned),motion75(unsigned,int);
extern unsigned info66(unsigned),edit66(unsigned,int);
extern void write66(unsigned,unsigned,unsigned);
#include "performance68.h"
#include "library69.h"
#include "samples70.h"
#include "takes72.h"
#include "media74.h"
static unsigned rate71;
extern unsigned sample73(unsigned,int);
static void preview73(unsigned n){
    if(step_held>=128||pp[sel][P_ENGINE]!=E_SAMPLE){audition(sel,n,100);return;}
    ft_set_module_param(0,V51_HIT,sel|((n&127)<<4)|(100u<<11)|(6u<<18)|(sample73(step_held,0)<<24));
    native_flash[sel]=80;
}
#include "kit81.h"
static volatile unsigned test88,pcm88;
static unsigned bad88,kit_result89;
static void menu_value(unsigned item, char *out) {
    if(item==M_RETURN||item==M_TEST88){strcpy(out,">");return;}
    if(item==M_KIT81){unsigned n=hit81(sel);if(n)number(out,n);else strcpy(out,"Off");return;}
    if(item>=M_MOTION75){unsigned v=motion75(item==M_LOCK75,0);if(v==255)strcpy(out,"Off");else number(out,v);return;}
    if(item==M_PCM73){unsigned v=sample73(128,0);if(v)number(out,v);else strcpy(out,"Part");return;}
    if(item==M_TAKE72){number(out,take72+1);return;}
    if(item==M_CLEAN72){strcpy(out,clean72==0?"Raw":clean72==1?"Trim":clean72==2?"Norm":"Both");return;}
    if(item>=M_SAVE72){strcpy(out,"PCM ");number(out+4,1+((sel+(trim65[sel]>>22))&3));return;}
    if(item==M_RATE71){strcpy(out,rate71==3?"1.5k 2.73s":rate71==2?"3k 1.37s":rate71?"6k 0.68s":"12k .34s");return;}
    if(item==M_BANK70){number(out,id70+1);return;}
    if(item==M_LOAD70){strcpy(out,"PCM ");number(out+4,1+((sel+(trim65[sel]>>22))&3));return;}
    if(item>=M_SLOT69){if(item==M_SLOT69)number(out,slot69+1);else strcpy(out,sv_phase?"Busy":"SHIFT +");return;}
    if(item>=M_SW68){show68(item-M_SW68,out);return;}
    if(item>=M_PAT66 && item<=M_KIND66){
        unsigned i=item-M_PAT66,n=info66(i);
        static const char *const types[]={"Empty","Step","Part","Pattern"};
        static const char *const lanes[]={"Velocity","Transpose","Gate","Accent"};
        if(i==11||i==3)strcpy(out,types[info66(3)]);
        else if(i==4||i==5)strcpy(out,"SHIFT");
        else if(i==8)strcpy(out,n?"On":"Off");
        else if(i==9)strcpy(out,lanes[n]);
        else number(out,n);
        return;
    }
    uint8_t *p = pp[sel];
    out[0] = 0;
    switch (item) {
    case M_PART: out[0] = 'P'; number(out + 1, sel + 1); break;
    case M_ENGINE: strcpy(out, engine_names[p[P_ENGINE]]); break;
    case M_PAN:
        if (p[P_PAN] == 128) strcpy(out, "C");
        else { out[0] = p[P_PAN] < 128 ? 'L' : 'R'; number(out + 1, p[P_PAN] < 128 ? 128 - p[P_PAN] : p[P_PAN] - 128); }
        break;
    case M_LDEST: strcpy(out, lfo_dest_names[lfo[sel][LF_DEST]]); break;
    case M_LWAVE: strcpy(out, lfo_wave_names[lfo[sel][LF_WAVE]]); break;
    case M_LRATE: number(out, lfo[sel][LF_RATE]); break;
    case M_LDEPTH: if (lfo[sel][LF_DEPTH]) number(out, lfo[sel][LF_DEPTH]); else strcpy(out, "Off"); break;
    case M_ERATE: number(out, p[P_RATE]); break;
    case M_EDEPTH: number(out, p[P_DEPTH]); break;
    case M_IFX: strcpy(out, ifx_names[p[P_IFX]]); break;
    case M_MIX: number(out, p[P_MIX]); break;
    case M_IFXON: strcpy(out, p[P_IFXON] ? "On" : "Off"); break;
    case M_MUTE: strcpy(out, native_muted(sel) ? "Muted" : "Plays"); break;
    case M_LOCK: strcpy(out, lock_mask == 0xffff ? "All" : (lock_mask >> sel) & 1 ? "This part" : lock_mask ? "Some" : "Off"); break;
    case M_PADS: strcpy(out, pad_names[padmode]); break;
    case M_POLY63: if(melodic63(sel))number(out,1+(synth63[sel][0]&3));else strcpy(out,"Mono");break;
    case M_FILTER63: strcpy(out,filters63[(synth63[sel][0]>>2)&7]);break;
    case M_AMP63: strcpy(out,(synth63[sel][0]&32)?"ADSR":"Drum");break;
    case M_SUS63: case M_REL63: case M_EG63: number(out,synth63[sel][item-M_SUS63+1]);break;
    case M_SCALE63: strcpy(out,scales63[scale63]);break;
    case M_ROOT63: strcpy(out,roots63[root63]);break;
    case M_CHORD63: strcpy(out,chords63[chord63]);break;
    case M_SOURCE65:strcpy(out,source65==2?"Master":source65?"Input R":"Input L");break;
    case M_THRESHOLD65:number(out,threshold65);break;
    case M_RECORD65:strcpy(out,"Shift + dial");break;
    case M_START65:number(out,trim65[sel]&63);break;
    case M_END65:number(out,64-((trim65[sel]>>6)&63));break;
    case M_POINT65:number(out,(trim65[sel]>>12)&63);break;
    case M_CHOP65:strcpy(out,((trim65[sel]>>18)&3)==3?"Attack 16":((trim65[sel]>>18)&3)==1?"8":(trim65[sel]&(3<<18))?"16":"Off");break;
    case M_REV65:case M_LOOP65:strcpy(out,(trim65[sel]&(1u<<(20+item-M_REV65)))?"On":"Off");break;
    case M_SLOT65:number(out,1+((sel+(trim65[sel]>>22))&3));break;
    case M_TYPE64:strcpy(out,names64[effect64]);break;
    case M_XY: strcpy(out, xy_names[xy_mode]); break;
    case M_MASTER: strcpy(out, master_on ? "On" : "Off"); break;
    case M_LIMIT: strcpy(out, limiter ? "On" : "Off"); break;
    case M_VOICES: number(out, voices); break;
    case M_MEM: strcpy(out, mem_names[mem_idx]); break;
    case M_RGB: strcpy(out, rgb_names[rgb_mode]); break;
    case M_SCREEN: strcpy(out, screen_names[screen_colour]); break;
    case M_LIGHTS: strcpy(out, light_names[light_mode]); break;
    case M_AFN: strcpy(out, fn_names[assign_fn]); break;
    case M_TEMPO: number(out, tempo); break;
    case M_LENGTH: number(out, native_len(sel)); break;
    case M_PEAK: number(out, peak_view * 100u / 32767u); strcat(out, "% c"); number(out + strlen(out), clip_view); break;
    case M_METER: strcpy(out, meter_enabled ? "Shown" : "Hidden"); break;
    case M_CHANNEL: number(out, channel + 1); break;
    case M_IN67:strcpy(out,route67==2?"Keys":route67?"Parts":"Off");break;
    case M_OUT67:strcpy(out,output67==2?"Random":output67?"On":"Off");break;
    case M_SYNC: strcpy(out, sync_mode == 0 ? "Internal" : sync_mode == 1 ? "Follow" : "Lead"); break;
    case M_CHANCE: strcpy(out, chance_on ? "On" : "Off"); break;
    case M_FX: case M_SAVE: case M_LOAD: case M_ASSIGN: case M_HELP: case M_SETUP: case M_LOG62: case M_DEV: case M_POWER: strcpy(out, ">"); break;
    default: if (item < sizeof menu_param && menu_param[item] != 255) number(out, p[menu_param[item]]); break;
    }
}

static void setup_start(void);
static void lock_toggle(unsigned all);

static unsigned assignable(unsigned f) { return f != F_PLAY && f != F_MENU && f != F_SHIFT; }

static int busy92(void){
    return running||recording||phase_io||sv_phase||UP_WRITING(up_phase)||up_phase==UP_RECV||test88==1||test88==2;
}
#include "session97.h"
static void menu_change(unsigned item, int d) {
    if(item==M_RETURN){
        if(busy92())gui_post("Stop / wait for I/O");
        else if(d>0)open_view(V_RETURN);
        return;
    }
    if(item==M_TEST88){if(test88!=2){test88=1;view=V_LOG62;gui_dirty=1;}return;}
    if(item==M_KIT81){if(!part_locked(sel))assign81(sel,(hit81(sel)+(d>0?1:10))%11);return;}
    if(item>=M_MOTION75){if(!part_locked(sel)){motion75(item==M_LOCK75,g_shift_held?999:d);gui_dirty=1;}return;}
    if(item==M_PCM73){
        if(pp[sel][P_ENGINE]!=E_SAMPLE){gui_post("Select SAMPLE");return;}
        if(!part_locked(sel)){sample73(128,d);gui_dirty=1;}return;
    }
    if(item==M_TAKE72){take72=(take72+d+64)%64;gui_dirty=1;return;}
    if(item==M_CLEAN72){clean72=(clean72+d+4)%4;gui_dirty=1;return;}
    if(item>=M_SAVE72){if(g_shift_held&&d>0)begin72(item==M_SAVE72);else gui_post("SHIFT + turn right");return;}
    if(item==M_RATE71){rate71=(rate71+d)&3;gui_dirty=1;return;}
    if(item==M_BANK70){id70=(id70+d*(g_shift_held?16:1))&255;gui_dirty=1;return;}
    if(item==M_LOAD70){if(g_shift_held&&d>0)begin70();else gui_post("SHIFT + turn right");return;}
    if(item==M_SLOT69){slot69=(slot69+d+64)%64;gui_dirty=1;return;}
    if(item>=M_READ69){if(g_shift_held&&d>0)begin69(item==M_WRITE69);else gui_post("SHIFT + turn right");return;}
    if(item>=M_SW68){adjust68(item-M_SW68,d);return;}
    if(item>=M_PAT66 && item<=M_KIND66){
        unsigned i=item-M_PAT66;
        if((i==4||i==5||i==7||i==10)&&!g_shift_held){gui_post("Hold SHIFT");return;}
        if((i==4||i==5||i==1)&&lock_mask){gui_post("Unlock parts");return;}
        if(i==10&&part_locked(sel))return;
        if(!edit66(i,d))gui_post(running?"Stop first":"Check clip or chain");
        else if(i==3||i==4||i==5||i==7||i==10)gui_post("Done");
        else if(!i)gui_post_param(running?"Queued ":"Pattern ",(info66(0)-1+(running?d:0)+8)%8+1);
        gui_dirty=1;return;
    }
    uint8_t *p = pp[sel];
    int v;
    switch (item) {
    case M_PART: select_part((sel + d + 16) & 15); break;
    case M_ENGINE: part_set(sel, P_ENGINE, (p[P_ENGINE] + d + E_COUNT) % E_COUNT); audition(sel, native_lead_note(sel), 100); break;
    case M_LDEST: lfo_set(LF_DEST, (lfo[sel][LF_DEST] + d + LFO_DESTS) % LFO_DESTS); break;
    case M_LWAVE: lfo_set(LF_WAVE, (lfo[sel][LF_WAVE] + d + LFO_WAVES) % LFO_WAVES); break;
    case M_LRATE: case M_LDEPTH: { unsigned f = item == M_LRATE ? LF_RATE : LF_DEPTH; v = lfo[sel][f] + 4 * d; lfo_set(f, v < 0 ? 0 : v > 255 ? 255 : v); break; }
    case M_ERATE: case M_EDEPTH: { unsigned k = item == M_ERATE ? P_RATE : P_DEPTH; v = p[k] + 4 * d; part_set(sel, k, v < 0 ? 0 : v > 255 ? 255 : v); break; }
    case M_IFX: part_set(sel, P_IFX, (p[P_IFX] + d + IFX_N) % IFX_N); part_set(sel, P_IFXON, p[P_IFX] != 0); break;
    case M_MIX: v = p[P_MIX] + 8 * d; part_set(sel, P_MIX, v < 0 ? 0 : v > 255 ? 255 : v); break;
    case M_IFXON: part_set(sel, P_IFXON, !p[P_IFXON]); break;
    case M_MUTE: native_mute(sel); break;
    case M_LOCK: lock_toggle(d > 0 ? 0 : 1); break;
    case M_PADS: padmode = (padmode + d + PM_COUNT) % PM_COUNT; native_set_scenes(padmode == PM_SCENES); break;
    case M_POLY63: case M_FILTER63: case M_AMP63: case M_SUS63: case M_REL63: case M_EG63:{
        if(part_locked(sel))break;
        uint8_t *c=synth63[sel];
        unsigned k=item<M_SUS63?0:item-M_SUS63+1;
        if(item==M_POLY63){if(!melodic63(sel))break;c[0]=(c[0]&~3)|((c[0]+d)&3);}
        else if(item==M_FILTER63)c[0]=(c[0]&~28)|((((c[0]>>2&7)+7+d)%7)<<2);
        else if(item==M_AMP63)c[0]^=32;
        else {v=c[k]+d*8;c[k]=v<0?0:v>255?255:v;}
        send63(sel,k); break;
    }
    case M_ROOT63:root63=(root63+12+d)%12;break;
    case M_SCALE63:scale63=(scale63+7+d)%7;break;
    case M_CHORD63:chord63=(chord63+3+d)%3;break;
    case M_START65: case M_END65: case M_POINT65: case M_CHOP65: case M_REV65: case M_LOOP65: case M_SLOT65:{
        static const unsigned char shifts[]={0,6,12,18,20,21,22}, masks[]={63,63,63,3,1,1,3};
        unsigned k=item-M_START65,t=trim65[sel],sh=shifts[k],mask=masks[k];
        int max=k==0?63-((t>>6)&63):k==1?63-(t&63):63;
        int x=(int)((t>>sh)&mask)+(k==1?-d:d);
        if(k<3)x=x<0?0:x>max?max:x;
        else x=(x+4)%4;
        trim65[sel]=(t&~(mask<<sh))|(((unsigned)x&mask)<<sh);send65(sel);break;
    }
    case M_SOURCE65:source65=(source65+3+d)%3;break;
    case M_THRESHOLD65:threshold65=(threshold65+16+d)&15;break;
    case M_RECORD65:
        if(!g_shift_held){gui_post("Hold SHIFT");return;}
        ft_set_module_param(0,0x3128,d<0?0:(rate71<<8)+(threshold65<<4)+1+source65*4+((sel+(trim65[sel]>>22))&3));
        gui_post(d<0?"Cancel request":"Capture request");return;
    case M_TYPE64:
        off64();effect64=(effect64+17+d)%17;xy_mode=effect64?5:1;xy_hold=0;break;
    case M_XY: off64();xy_mode = (xy_mode + d + 6) % 6; break;
    case M_MASTER: master50(!master_on); break;
    case M_LIMIT: limiter = !limiter; ft_set_module_param(0, V51_MASTER, limiter); break;
    case M_VOICES: voices = voices == 8 ? (d > 0 ? 12 : 16) : voices == 12 ? (d > 0 ? 16 : 8) : (d > 0 ? 8 : 12);
        ft_set_module_param(0, V51_MASTER, 0x200 | voices); break;
    case M_MEM: mem_idx = (mem_idx + d + 5) % 5; break;
    case M_RGB: rgb_mode = (rgb_mode + d + 10) % 10; break;
    case M_SCREEN: screen_colour = (screen_colour + d + 8) & 7; if (!screen_colour) screen_colour = d > 0 ? 1 : 7;   // never fully dark
        dev_lcd_set_backlight(screen_colour & 1, (screen_colour >> 1) & 1, (screen_colour >> 2) & 1); break;
    case M_LIGHTS: light_mode = (light_mode + d + 4) & 3; break;
    case M_AFN: do assign_fn = (assign_fn + d + F_COUNT) % F_COUNT; while (!assign_fn || !assignable(assign_fn)); break;
    case M_FX: open_view(V_FX); return;
    case M_SAVE: case M_LOAD: save_mode = item == M_LOAD; open_view(V_SAVE); return;
    case M_ASSIGN: open_view(V_ASSIGN); return;
    case M_HELP: open_view(V_HELP); return;
    case M_TEMPO: set_tempo((int)tempo + d); break;
    case M_LENGTH: v = (int)native_len(sel) + d; native_length(v < 1 ? 1 : v > 128 ? 128 : v); break;
    case M_METER: meter_set(!meter_enabled); break;
    case M_SETUP: setup_start(); return;
    case M_CHANNEL: channel = (channel + d + 16) & 15; break;
    case M_IN67:route67=(route67+d+3)%3;break;
    case M_OUT67:panic67();output67=(output67+(d>0?1:2))%3;break;
    case M_SYNC: if (!running) sync_mode = (sync_mode + d + 3) % 3; break;
    case M_CHANCE: chance_on = native_chance_toggle(); break;
    case M_DEV: view = V_DEV; developer = true; break;
    case M_LOG62: if(test88==3)test88=0;read64();record62(10,0,pattern62()+1,0); view=V_LOG62; break;
    case M_POWER: read64();view = V_POWER; break;
    case M_PEAK: break;
    default:
        if (item < sizeof menu_param && menu_param[item] != 255) {
            v = p[menu_param[item]] + 4 * d;
            part_set(sel, menu_param[item], v < 0 ? 0 : v > 255 ? 255 : v);
        }
        break;
    }
    gui_dirty = 1;
}

/*----- FX page: the signal chain of the selected part ----------------*/

enum { X_IFX, X_MIX, X_ON, X_SEND, X_DSEND, X_DELAY, X_FEED, X_ROOM, X_DRIVE, X_WET, X_SWING, X_MASTER, X_DUCK, X_COUNT };
static const char *const fx_labels[X_COUNT] = {"Insert type", "Insert amount", "Insert on", "Echo send", "Echo on",
    "Delay level", "Delay repeats", "Room level", "Drive", "Echo level all", "Swing", "Master FX", "Kick duck"};
static const uint8_t fx_bus[X_COUNT] = {255, 255, 255, 255, 255, 1, 2, 3, 7, 255, 255, 255, 255};
static void fx_value(unsigned i, char *out) {
    uint8_t *p = pp[sel];
    out[0] = 0;
    if (i == X_IFX) strcpy(out, ifx_names[p[P_IFX]]);
    else if (i == X_MIX) pct(out, p[P_MIX], 255);
    else if (i == X_ON) strcpy(out, p[P_IFXON] ? "On" : "Off");
    else if (i == X_SEND) pct(out, p[P_SEND], 255);
    else if (i == X_MASTER) strcpy(out, master_on ? "On" : "Off");
    else if (i == X_DSEND) strcpy(out, slot_on(sel, 1) ? "On" : "Off");
    else if (i == X_WET) pct(out, mfx_mix, 128);
    else if (i == X_SWING) number(out, native_swing());
    else if (i == X_DUCK) pct(out, duck_amt, 255);
    else pct(out, busv[fx_bus[i]], 255);
}
static void fx_change(unsigned i, int d) {
    int v;
    if (i == X_IFX || i == X_ON) { menu_change(i == X_IFX ? M_IFX : M_IFXON, d); return; }
    if (i == X_MASTER) { master50(!master_on); return; }
    if (i == X_DSEND) { slot_toggle(1, 0); return; }
    if (i == X_WET) { v = mfx_mix + 8 * d; mfx_set(v < 0 ? 0 : v); return; }
    if (i == X_DUCK) { v = duck_amt + 16 * d; duck_amt = v < 0 ? 0 : v > 240 ? 240 : v; ft_set_module_param(0, V51_MASTER, (6u << 16) | duck_amt); return; }
    if (i == X_SWING) { swing_set((int)native_swing() + d < 0 ? 0 : native_swing() + d); return; }
    if (i == X_MIX || i == X_SEND) {
        unsigned k = i == X_MIX ? P_MIX : P_SEND;
        v = pp[sel][k] + 8 * d; part_set(sel, k, v < 0 ? 0 : v > 255 ? 255 : v); return;
    }
    v = busv[fx_bus[i]] + 8 * d;
    bus_set(fx_bus[i], v < 0 ? 0 : v > 255 ? 255 : v);
}

/*----- Shortcut help --------------------------------------------------*/

static const char *const help_lines[] = {
    "-- Touch FX --","Menu: Touch FX","X shape / Y amount","MFX HOLD latch",
    "-- Keys --","MENU Poly 1-4","Scale / Key / Chord","XY Keys: X note Y vel","LP HP BP 12/24/Off","EG INT: filter depth",
    "-- Notes --","4/5 semitone -/+","SHIFT+4/5 octave","Hold step+PITCH note","Step+SHIFT+PITCH all",
    "-- FX --","28 Insert  29 Echo","31 next  SHIFT prev","31+VALUE amount","SHIFT+IFX FX page",
    "-- Sequencer --","11/15 page -/+","Step+VALUE chance","30 chance on/off",
    "-- Samples --","SHIFT+MENU then","Pads 10-13 load 1-4","Select SAMPLE engine",
    "-- More controls --","BACK/FWD    part -/+", "SHIFT+BACK/FWD page", "CUTOFF      tone", "RES knob    resonance",
    "SHIFT+DECAY send", "SHIFT+ATTACK ins FX", "Hold MUTE+pad  mute", "SHIFT+MUTE unmute all",
    "MUTE: SHIFT+pad solo", "SHIFT+EXIT  lock", "SHIFT+AMP EG eng undo",
    "WRITE       save", "SHIFT+WRITE load", "Tap MENU    menu", "SHIFT+MENU  developer",
    "Hold mode btn = temp", "SHIFT+28/29 all",
    "IFX EDIT    fader A/B", "SHIFT+IFX EDIT mix", "Far dials   chance",
    "MOD dial    LFO target", "SHIFT+MOD   LFO wave", "SPEED/DEPTH LFO",
    "Hold step+OSC note+-1"};
#define HELP_COUNT (sizeof help_lines / sizeof help_lines[0])

static void lock_toggle(unsigned all) {
    if (all) lock_mask = lock_mask ? 0 : 0xffff;
    else lock_mask ^= 1u << sel;
    gui_post(lock_mask == 0xffff ? "All parts locked" : !lock_mask ? "Unlocked" : (lock_mask >> sel) & 1 ? "Part locked" : "Part unlocked");
    gui_dirty = 1;
}

/*----- Setup wizard ---------------------------------------------------*/

// Codes below 100 are button functions, 100 + role are knob or dial roles.
static const uint8_t setup_order[] = {F_REC, F_STOP, F_IFX, F_MFX, F_HOLD, F_EXIT, F_LEFT, F_RIGHT,
    F_TAP, F_TRIG, F_SEQ, F_KEYS, F_MUTE, F_ERASE, F_PATSET, F_JUMP, F_WRITE,
    100 + ROLE_PAN, 100 + ROLE_WET, 100 + ROLE_VALUE};
static const char *const setup_names[] = {"REC", "STOP", "INSERT FX", "MASTER FX", "MFX HOLD", "EXIT",
    "< BACK", "FORWARD >", "TAP", "TRIGGER", "SEQUENCER", "KEYBOARD", "PART MUTE", "PART ERASE",
    "PATTERNSET", "STEP JUMP", "WRITE", "PAN KNOB", "IFX EDIT", "VALUE DIAL"};
#define SETUP_COUNT (sizeof setup_order)
static uint8_t setup_at;

static void setup_start(void) { view = V_SETUP; setup_at = 0; gui_post("Shift skips, Menu ends"); gui_dirty = 1; }

static void setup_next(void) {
    if (++setup_at >= SETUP_COUNT) { view = V_HOME; gui_post("Setup done"); }
    gui_dirty = 1;
}

static void bind_button(unsigned id, unsigned fn) {
    if (id >= NBTN || fn == F_NONE || fn >= F_COUNT) return;
    for (unsigned i = 0; i < NBTN; i++) if (btn_fn[i] == fn) btn_fn[i] = F_NONE;
    if (btn_fn[id] == F_REC) rec_id = 255;
    btn_fn[id] = fn;
    if (fn == F_REC) rec_id = id;
    if (fn >= F_REC && fn <= F_HOLD) learned50 |= 1u << (fn - F_REC);
}

static void bind_role(unsigned role, unsigned id) {
    if (role > 2 || id > 127) return;
    if (role != ROLE_VALUE) for (unsigned r = 0; r < 2; r++)
        if (r != role && roles[r] == id) roles[r] = role_default[r] != id ? role_default[r] : 255;
    roles[role] = id;
    learned50 |= role == ROLE_PAN ? 32 : role == ROLE_WET ? 128 : 64;
}

// kind 0 button, 1 knob, 2 encoder. Returns true when Setup consumed the event.
static bool setup_input(unsigned kind, unsigned id) {
    if (view != V_SETUP) return false;
    unsigned want = setup_order[setup_at];
    if (kind == 0 && want < 100) {
        if (id == BUTTON_PLAY || id == BUTTON_MENU || id == BUTTON_SHIFT) return true;
        bind_button(id, want);
    } else if (kind > 0 && want >= 100) {
        if ((want == 100 + ROLE_VALUE) != (kind == 2)) return true;
        static uint8_t last_id = 255, run;
        run = id == last_id ? run + 1 : 1; last_id = id;
        if (kind == 1 && run < 4) return true;
        last_id = 255; run = 0;
        bind_role(want - 100, id);
    } else return true;
    gui_post_param("Bound ID ", id);
    setup_next();
    return true;
}

/*----- Pad colours and panel LEDs -------------------------------------*/

static uint8_t led_want[LED_COUNT], led_sent[LED_COUNT];
static unsigned led_cursor, blink;

static void want(unsigned led, unsigned on) { if (led < LED_COUNT) led_want[led] = on ? LED_ON : 0; }
// 56: pads take a brightness (0..4 per colour), so red + blue mix into shades:
// red, crimson, pink, magenta, purple, violet, blue, and dim versions.
static void want_level(unsigned led, unsigned level) { if (led < LED_COUNT) led_want[led] = level ? LED_ON : 0; }   // 57: on/off only
static void pad_mix(unsigned pad, unsigned red, unsigned blue) {
    want_level(LED_PAD_0_RED + 2 * pad, red);
    want_level(LED_PAD_0_BLUE + 2 * pad, blue);
}

static void pad_rgb(unsigned pad, unsigned red, unsigned blue) {
    want(LED_PAD_0_RED + 2 * pad, red);
    want(LED_PAD_0_BLUE + 2 * pad, blue);
}

// Drums red, hats purple, tonal engines blue, samples purple (classic, on/off).
// 56 shades: each engine its own red/blue mix (levels 0..4).
static const uint8_t shade[E_COUNT][2] = {{4, 0}, {4, 1}, {2, 4}, {4, 2}, {0, 4}, {1, 4}, {3, 3}, {4, 3}, {3, 1}, {1, 2}, {0, 2}, {4, 4}, {2, 0}};
static void part_colour(unsigned part, unsigned *red, unsigned *blue) {
    unsigned e = pp[part][P_ENGINE];
    if (pad_shades) { *red = shade[e][0]; *blue = shade[e][1]; return; }
    *red = (e <= E_CLAP || e == E_SAMPLE || e == E_TEK) ? 4 : 0;
    *blue = (e == E_HAT || (e >= E_BASS && e != E_TEK)) ? 4 : 0;
}

static void lights_compose(void) {
    unsigned page = native_page(), head = native_playhead(sel), r, b, p;
    for (p = 0; p < 16; p++) {
        unsigned flash = native_flash[p] > 0;
        switch (view == V_MENU ? PM_PARTS : padmode) {
        case PM_STEPS: {
            unsigned k = 16 * page + p;
            unsigned onk = native_step_on(sel, k) && k < native_len(sel), pr = native_step_prob(sel, k);
            pad_mix(p, onk ? (pad_shades && pr < 100 ? 1 + pr / 34 : 4) : 0, running && head == k ? 4 : 0);   // dimmer = chance
            break;
        }
        case PM_PARTS:
            part_colour(p, &r, &b);
            if (native_muted(p)) r = b = 0;
            if (p == sel && (blink & 256)) r = b = 4;
            if (flash) { r = r ? 0 : 4; b = b ? 0 : 4; }
            pad_mix(p, r, b);
            break;
        case PM_KEYS: {
            static const uint16_t black = 0x54a; // C# D# F# G# A#
            unsigned note = p % 12, down = keys_down == p + 1;
            pad_rgb(p, down || note == 0, !down && !((black >> note) & 1));
            break;
        }
        case PM_MUTE:
            pad_rgb(p, flash, !native_muted(p));
            break;
        default: {
            unsigned now = native_scene_now(), next = native_scene_next();
            pad_rgb(p, p == now || (p == next && (blink & 128)), p != now);
            break;
        }
        }
        if (view == V_SETUP) pad_rgb(p, p < setup_at * 16 / SETUP_COUNT, 0);
        if (view == V_SAVE) {
            unsigned st = save_ready ? slot_state[p] : 0;
            if (p == save_sel) pad_rgb(p, blink & 128, 1);
            else pad_rgb(p, st == 2, st == 1);
        }
    }
    unsigned e = pp[sel][P_ENGINE];
    static const uint8_t rgb[E_COUNT] = {1, 3, 6, 5, 4, 2, 7, 7, 3, 6, 4, 1, 5};
    unsigned colour = rgb_mode == 0 ? rgb[e] : rgb_mode == 9 ? (running && (native_playhead(sel) & 3) == 0 ? rgb[e] : 0) : rgb_mode - 1;
    for (unsigned n = 0; n < 12; n++) want(LED_RGB_2_RED + n, (colour >> (n % 3)) & 1);
    want(LED_PLAY, running);
    want(LED_REC, recording);
    want(LED_STOP, !running);
    want(LED_IFX, pp[sel][P_IFXON] && pp[sel][P_IFX]);
    want(LED_MASTER_FX, master_on);
    want(LED_MFX_HOLD, xy_hold);
    want(LED_MENU, view == V_MENU || view == V_SETUP);
    want(LED_SHIFT, g_shift_held);
    want(LED_EXIT, view != V_HOME);
    want(LED_TRIGGER, padmode == PM_PARTS);
    want(LED_SEQUENCER, padmode == PM_STEPS);
    want(LED_KEYBOARD, padmode == PM_KEYS);
    want(LED_PART_MUTE, padmode == PM_MUTE);
    want(LED_PATTERN_SET, padmode == PM_SCENES);
    want(LED_STEP_JUMP, page);
    want(LED_LPF, pp[sel][P_IFX] == 4);
    want(LED_HPF, pp[sel][P_IFX] == 5);
    want(LED_BPF, pp[sel][P_IFX] == 2);
    unsigned beat = running && head != 255 ? (head >> 2) & 3 : 4;
    want(LED_TAP, running && head != 255 && (head & 3) == 0);
    static const uint8_t bars[4] = {LED_BAR_0_RED, LED_BAR_1_RED, LED_BAR_2_RED, LED_BAR_3_RED};
    static const uint8_t bars_b[4] = {LED_BAR_0_BLUE, LED_BAR_1_BLUE, LED_BAR_2_BLUE, LED_BAR_3_BLUE};
    for (unsigned i = 0; i < 4; i++) { want(bars[i], i == beat); want(bars_b[i], i == (page & 3)); }
    // Light control: All, Pads only, Panel only, Off. The RGB light follows its own setting.
    for (unsigned i = 0; i < LED_COUNT; i++) {
        unsigned pad = i >= LED_PAD_0_RED && i < LED_PAD_0_RED + 32, rgbl = i >= LED_RGB_2_RED && i < LED_RGB_2_RED + 12;
        if (light_mode == 3 || (light_mode == 1 && !pad && !rgbl) || (light_mode == 2 && pad)) led_want[i] = 0;
    }
}

// At most two LED messages per tick, changed LEDs only, round robin.
static void lighting_tick(void) {
    unsigned sent = 0, scanned = 0;
    if (base_pending || pad_pending) { memset(led_sent, 2, sizeof led_sent); base_pending = pad_pending = 0; }
    if (!(++blink & 15)) lights_compose();
    while (sent < 2 && scanned++ < LED_COUNT) {
        unsigned i = led_cursor;
        led_cursor = (led_cursor + 1) % LED_COUNT;
        if (led_want[i] != led_sent[i]) {
            led_sent[i] = led_want[i];
            ft_set_led((t_led_index)i, led_want[i]);   // 56: brightness 0..255
            sent++;
        }
    }
}

/*----- Screens --------------------------------------------------------*/

static void header(const char *left, const char *right) {
    gfx_fill(0, 0, 128, 9, 1);
    gfx_text(2, 1, left, 0);
    gfx_text(126 - 6 * (int)strlen(right), 1, right, 0);
    if ((lock_mask >> sel) & 1) gfx_icon(126 - 6 * (int)strlen(right) - 10, 0, lock_icon, 0);
}

// 55: tribal thorn + circuit node tile for the side bands of the menu screens.
// 7 px wide, 16 rows, bit 6 = outer column; the right band is mirrored.
static const uint8_t band_tile[16] = {64, 96, 48, 24, 8, 9, 29, 21, 29, 9, 8, 24, 48, 96, 64, 8};
static int list_l = 0, list_r = 125;      // list area; menu screens leave room for the bands
static void bands(int y0, int y1) {
    for (int y = y0; y < y1; y++) {
        unsigned t = band_tile[(y - y0) & 15];
        for (int c = 0; c < 7; c++)
            if (t & (64 >> c)) { gfx_pixel(c, y, 1); gfx_pixel(127 - c, y, 1); }
    }
    // circuit traces closing the bands under the header and at the bottom
    gfx_fill(0, y0 - 1, 7, 1, 1); gfx_fill(121, y0 - 1, 7, 1, 1);
    for (int x = 0; x < 128; x += 4) gfx_pixel(x + ((x >> 2) & 1) * 2, 62, 1);
    gfx_fill(0, 63, 128, 1, 1);
}

// A scrolling list of label/value rows starting at y0 with `rows` rows.
static void paint_list(unsigned count, unsigned at, unsigned rows, int y0,
                       const char *(*label)(unsigned), void (*value)(unsigned, char *)) {
    char v[16];
    unsigned top = at < rows / 2 ? 0 : at + rows - rows / 2 > count ? count - rows : at - rows / 2;
    for (unsigned r = 0; r < rows && top + r < count; r++) {
        unsigned item = top + r;
        int y = y0 + 10 * r, on = item != at;
        if (!on) {
            gfx_fill(list_l, y, list_r - list_l, 10, 1);
            if (list_l) {   // thorn tips on the selected row, pointing at it from both bands
                for (int i = 0; i < 4; i++) { gfx_fill(list_l - 1 - i, y + 1 + i, 1, 8 - 2 * i, 1); gfx_fill(list_r + i, y + 1 + i, 1, 8 - 2 * i, 1); }
                gfx_pixel(list_l, y, 0); gfx_pixel(list_l, y + 9, 0); gfx_pixel(list_r - 1, y, 0); gfx_pixel(list_r - 1, y + 9, 0);
            }
        }
        gfx_text(list_l + 3, y + 1, label(item), on);
        if (value) { value(item, v); gfx_text(list_r - 3 - 6 * (int)strlen(v), y + 1, v, on); }
    }
    if (!list_l) gfx_fill(126, y0 + (10 * rows * top) / count, 2, (10 * rows * rows) / count, 1);
    else {          // scroll position as a lit node on a dotted rail inside the left band
        int ry = y0 + (10 * rows * top) / count, rh = (10 * rows * rows) / count;
        gfx_fill(1, ry, 2, rh, 1);
    }
}
static const char *menu_label(unsigned i) { return menu_labels[i]; }
static const char *fx_label(unsigned i) { return fx_labels[i]; }
static const char *help_label(unsigned i) { return help_lines[i]; }

static void status_line(void) {
    gfx_text(1, 56, meter_enabled && gui_meter[0] ? gui_meter : gui_status, 1);
}

static void kick_page68(void){
    const uint8_t *p=pp[sel];
    const unsigned idx[]={P_SHAPE,P_DEPTH,P_RES,P_DECAY};
    const char *names[]={"Sweep","Click","Drive","Tail"};
    for(unsigned i=0;i<4;i++){
        char s[6];number(s,p[idx[i]]);
        gfx_text(1+(i&1)*64,11+10*(i>>1),names[i],1);
        gfx_text(38+(i&1)*64,11+10*(i>>1),s,1);
    }
    // Envelope sketch, no audio readback.
    int env=24576,phase=0,sweep=p[P_SHAPE]*4,last=42;
    for(int x=0;x<126;x++){
        phase=(phase+54+sweep/6)&1023;
        sweep-=sweep>>(2+(p[P_RATE]>>6));
        int wave=phase<512?phase-256:768-phase;
        int y=42-((wave*env)>>19);
        if(x<3)y=42-(int)p[P_DEPTH]/22;
        int lo=y<last?y:last;
        gfx_fill(x+1,lo,1,1+(last>y?last-y:y-last),1);
        last=y;env-=env/(6+p[P_DECAY]/3);
    }
    status_line();
}
static __attribute__((noinline)) void paint_home(void) {
    char left[16], right[12];
    left[0] = 'P'; number(left + 1, sel + 1);
    strcat(left, sel < 9 ? "  " : " ");
    strcat(left, engine_names[pp[sel][P_ENGINE]]);
    number(right, tempo);
    strcat(right, running ? " \x10" : " \x16");
    if(padmode==PM_SCENES){unsigned q=launch75(255);strcpy(left,"Pat ");number(left+4,info66(0));if(q){left[5]=62;number(left+6,q);}strcpy(right,"L");number(right+1,native_len(sel));strcat(right,"/");number(right+strlen(right),info66(1));}
    header(left, right);
    if(kick68&&(pp[sel][P_ENGINE]==E_KICK||pp[sel][P_ENGINE]==E_TEK)){kick_page68();return;}
    if (recording) gfx_fill(90, 2, 5, 5, 0);
    for (unsigned s = 0; s < 2; s++) {   // 56/60: Insert, Echo of this part: filled = on
        if (slot_on(sel, s)) gfx_fill(64 + 5 * s, 2, 4, 5, 0);
        else gfx_pixel(65 + 5 * s, 6, 0);
    }
    for (unsigned g = 0; g < 8; g++) gfx_fill(16 * g + 2 + (g != native_page()) * 5, 44, g == native_page() ? 12 : 2, 1, 1);
    for (unsigned p = 0; p < 16; p++) {
        int x = (p & 7) * 16, y = 11 + (p >> 3) * 17;
        int on = p != sel;
        if (!on) gfx_fill(x, y, 16, 16, 1);
        gfx_icon(x + 4, y + 1, icons[pp[p][P_ENGINE]], on);
        gfx_digits(x + (p < 9 ? 7 : 5), y + 10, p + 1, on);
        if (native_muted(p)) for (int i = 0; i < 14; i++) gfx_pixel(x + 1 + i, y + 1 + i, on);
        if ((lock_mask >> p) & 1) { gfx_fill(x + 12, y + 2, 3, 3, on); gfx_pixel(x + 13, y + 1, on); }
        if (native_flash[p]) gfx_fill(x + 2, y + 15, 12, 1, on);
    }
    unsigned page = native_page(), head = native_playhead(sel), len = native_len(sel);
    for (unsigned i = 0; i < 16; i++) {
        unsigned k = 16 * page + i;
        int x = i * 8;
        if (k >= len) { gfx_pixel(x + 4, 48, 1); continue; }
        if (native_step_on(sel, k)) {
            gfx_fill(x + 1, 46, 6, 6, 1);
            if (native_step_prob(sel, k) < 100) gfx_fill(x + 3, 48, 2, 2, 0);   // 56: step with a chance
            if (native_step_cond93(sel, k)) gfx_fill(x + 2, 47, 4, 1, 0);         // 93: step with a condition
        } else gfx_frame(x + 1, 46, 6, 6);
        if (running && head == k) gfx_fill(x + 1, 53, 6, 1, 1);
    }
    status_line();
}

static void paint_menu(void) {
    char title[12];
    strcpy(title, "MENU  P");
    number(title + 7, sel + 1);
    header(title, "");
    gfx_icon(116, 0, icons[pp[sel][P_ENGINE]], 0);
    list_l = 11; list_r = 117;
    bands(10, 62);
    paint_list(M_COUNT, menu_at, 5, 10, menu_label, menu_value);
    list_l = 0; list_r = 125;
}

static void paint_fx(void) {
    char line[24], v[8];
    uint8_t *p = pp[sel];
    strcpy(line, "FX  P"); number(line + 5, sel + 1);
    header(line, engine_names[p[P_ENGINE]]);
    // Chain: engine > insert > send > master (delay, room) > out
    strcpy(line, engine_names[p[P_ENGINE]]); strcat(line, ">");
    strcat(line, p[P_IFXON] && p[P_IFX] ? ifx_names[p[P_IFX]] : "dry");
    strcat(line, ">out");
    gfx_text(1, 11, line, 1);
    strcpy(line, "echo "); pct(v, p[P_SEND], 255); strcat(line, v);
    strcat(line, master_on ? ">dly+room" : ">MFX off");
    gfx_text(1, 20, line, 1);
    gfx_fill(0, 29, 128, 1, 1);
    paint_list(X_COUNT, fx_at, 3, 31, fx_label, fx_value);
}

static void paint_help(void) {
    header("SHORTCUTS", "");
    list_l = 11; list_r = 117;
    bands(10, 62);
    paint_list(HELP_COUNT, help_at, 5, 10, help_label, 0);
    list_l = 0; list_r = 125;
}

static void paint_assign(void) {
    header("ASSIGN BUTTON", "");
    gfx_text2(4, 13, "PRESS");
    gfx_text2(4, 32, fn_names[assign_fn]);
    gfx_text(1, 56, "any free btn  EXIT no", 1);
}

static void paint_save(void) {
    char line[24];
    if (ask94) {   // 94: no DT128S.DGT: warn before making it here
        static const char *const w[6] = {"No save file found", "Safer: make it on PC", "If this goes wrong,", "it may softbrick:", "fix the card on PC", "SHIFT+WRITE: create"};
        header("SAVE FILE", sv_phase ? "busy" : "!");
        for (unsigned i = 0; i < 6; i++) gfx_text(1, 11 + 9 * i, i == 5 && sv_phase ? "Creating, wait" : w[i], 1);
        if (sv_phase == 7) sv_phase = 6;   // 95: busy screen drawn, the next pass does the work
        return;
    }
    header(save_mode ? "LOAD" : "SAVE", sv_phase ? "busy" : "slot");
    for (unsigned p = 0; p < 16; p++) {
        int x = (p & 7) * 16, y = 11 + (p >> 3) * 17;
        unsigned st = save_ready ? slot_state[p] : 0, on = p != save_sel;
        if (!on) gfx_fill(x, y, 16, 16, 1);
        if (st == 1) gfx_icon(x + 4, y + 1, icons[slot_engines[p][0]], on);
        else if (!st) gfx_fill(x + 5, y + 5, 6, 1, on);   // empty slot: a dash
        if (st == 2) for (int i = 0; i < 12; i++) { gfx_pixel(x + 2 + i, y + 2 + i, on); gfx_pixel(x + 13 - i, y + 2 + i, on); }
        gfx_digits(x + (p < 9 ? 7 : 5), y + 10, p + 1, on);
    }
    if (sv_phase) {
        unsigned n = (sv_count + 511) / 512 + 1;
        gfx_frame(0, 46, 128, 8);
        gfx_fill(2, 48, (124 * (sv_pos + (sv_phase == SV_HEAD))) / n, 4, 1);
    } else if (save_sel < 16) {
        strcpy(line, "Slot "); number(line + 5, save_sel + 1);
        if (slot_state[save_sel] == 1) { strcat(line, "  "); number(line + strlen(line), slot_tempo[save_sel]); strcat(line, " bpm"); }
        else strcat(line, slot_state[save_sel] ? " damaged" : " empty");
        gfx_text(1, 46, line, 1);
        if(load_error62){gfx_text(1,56,gui_status,1);return;}
        gfx_text(1, 56, save_mode ? "WRITE load S+W sounds" : slot_state[save_sel] ? "WRITE overwrite" : "WRITE save  EXIT no", 1);
        return;
    }
    status_line();
}

static void paint_setup(void) {
    char step[12];
    number(step, setup_at + 1);
    strcat(step, "/");
    number(step + strlen(step), SETUP_COUNT);
    header("SETUP CONTROLS", step);
    unsigned code = setup_order[setup_at];
    gfx_text2(4, 13, code < 100 ? "PRESS" : code == 100 + ROLE_VALUE ? "TURN" : "MOVE");
    gfx_text2(4, 32, setup_names[setup_at]);
    gfx_text(1, 56, "SHIFT skip  MENU end", 1);
}

static void paint_dev(void) {
    char line[22];
    header("DEVELOPER", native_enabled ? "ARM seq" : "DSP seq");
    gfx_text(1, 11, "S+1 meter  1-3 SD", 1);
    strcpy(line, "4 sync ");
    number(line + 7, sync_mode);
    strcat(line, "  5 MIDI ");
    number(line + strlen(line), channel + 1);
    gfx_text(1, 20, line, 1);
    gfx_text(1, 29, "10-13 sample slots", 1);
    gfx_text(1, 38, "S+16 sequencer", 1);
    gfx_text(1, 47, "Shift+Menu: leave", 1);
    status_line();
}

// 59: Power screen. Freetribe drops panel MCU messages it does not know; the kernel now
// keeps the last one of each unknown id. Korg's firmware gets battery / adapter state from
// the panel MCU, so one of these is expected to change with the batteries. Learning screen
// until that id is confirmed on hardware.
extern uint8_t dt_panel_unknown[8][5], dt_panel_n;
extern uint16_t dt_panel_count[8];
static void hex2(char *o, unsigned v) { o[0] = "0123456789ABCDEF"[(v >> 4) & 15]; o[1] = "0123456789ABCDEF"[v & 15]; }
static void paint_power(void) {
    char line[22];
    header("POWER", "learning");
    if (!dt_panel_n) gfx_text(1, 12, "no panel data yet", 1);
    for (unsigned i = 0; i < dt_panel_n && i < 4; i++) {
        memset(line, ' ', 21); line[21] = 0;
        for (unsigned k = 0; k < 5; k++) hex2(line + 3 * k, dt_panel_unknown[i][k]);
        unsigned c = dt_panel_count[i] > 999 ? 999 : dt_panel_count[i];
        line[15] = 'x'; line[16] = '0' + c / 100; line[17] = '0' + c / 10 % 10; line[18] = '0' + c % 10; line[19] = 0;
        gfx_text(1, 11 + 9 * i, line, 1);
    }
    // 60 rev3: USB state. k: 1 PHY started by Digitribe, 2 already on. p: 2 = attached. s: setup packets. c: configured
    extern unsigned dt_usb_phase, dt_usb_bus, dt_usb_setups, dt_usb_cfg, dt_usb_phyup;
    strcpy(line, "USB k"); line[5] = '0' + dt_usb_phyup % 10; strcpy(line + 6, " p"); line[8] = '0' + dt_usb_phase % 10;
    strcpy(line + 9, " c"); line[11] = '0' + dt_usb_cfg % 10; strcpy(line + 12, " s"); hex2(line + 14, dt_usb_setups > 255 ? 255 : dt_usb_setups);
    strcpy(line + 16, " d"); hex2(line + 18, dt_usb_bus); line[20] = 0;
    gfx_text(1, 47, line, 1);
    extern unsigned dt_usb_last, dt_usb_how;   // 60 rev4: last USB setup request + value; rev5: a = how the address was taken (1 core flag, 2 wrapper, 3 timer)
    extern char dt_usb_hist[11]; extern unsigned dt_usb_resets;   // 60 rev6: request history + bus resets seen
    if (dt_panel_n < 3) { strcpy(line, "USB h"); memcpy(line + 5, dt_usb_hist, 10); strcpy(line + 15, " r"); hex2(line + 17, dt_usb_resets); line[19] = 0; gfx_text(1, 29, line, 1); }
    if (dt_panel_n < 4) { strcpy(line, "USB last "); for (unsigned k = 0; k < 4; k++) hex2(line + 9 + 2 * k, dt_usb_last >> (24 - 8 * k)); line[17] = ' '; line[18] = 'a'; line[19] = '0' + dt_usb_how % 10; line[20] = 0; gfx_text(1, 38, line, 1); }
    if(ramMask64==7){
        strcpy(line,"EBIU ");hex2(line+5,ram64[0]);line[7]=' ';
        for(unsigned j=0;j<4;j++)hex2(line+8+2*j,ram64[1]>>(24-8*j));
        line[16]=' ';hex2(line+17,ram64[2]);line[19]=0;gfx_text(1,56,line,1);
    }else status_line();
}

// 55: power-off prompt. A framed box over the current screen, then an ordered
// dither removes 1/16 of the pixels per step until the screen is empty.
static unsigned shutdown86;
static unsigned power_fade;      // 0 none, 1..17 while the power button is held
static void power_overlay(void) {
    static const uint8_t bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    gfx_fill(14, 18, 100, 28, 0);
    gfx_frame(14, 18, 100, 28); gfx_frame(16, 20, 96, 24);
    gfx_text(37, 23, "POWER OFF", 1);
    gfx_text(25, 33, "keep holding...", 1);
    unsigned level = power_fade - 1;            // 0..16 pixels of 16 removed
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 128; x++)
            if (bayer[y & 3][x & 3] < level) gfx_pixel(x, y, 0);
}

static void paint(void) {
    static unsigned last;
    unsigned now = systick_get();
    static unsigned quote_shown;
    if (splash_ticks) {
        if (splash_ticks <= 4000 && !quote_shown) {
            quote_shown = 1;
            gfx_clear();
            gfx_text(25, 4, "The right man", 1);
            gfx_text(10, 16, "in the wrong place", 1);
            gfx_text(28, 28, "can make all", 1);
            gfx_text(22, 40, "the difference", 1);
            gfx_text(25, 52, "in the world.", 1);
        }
        return;
    }
    if (!gui_dirty && !((running || sv_phase) && now - last >= 60)) return;
    if (now - last < 30) return;
    last = now; gui_dirty = 0;
    gfx_clear();
    if (view == V_MENU) paint_menu();
    else if (view == V_FX) paint_fx();
    else if (view == V_SAVE) paint_save();
    else if (view == V_ASSIGN) paint_assign();
    else if (view == V_HELP) paint_help();
    else if (view == V_SETUP) paint_setup();
    else if (view == V_DEV) paint_dev();
    else if(view==V_RETURN){
        header("ELECTRIBE","EXIT back");
        gfx_text(1,12,"Save first!",1);
        gfx_text(1,23,"SHIFT+RIGHT: off",1);
        gfx_text(1,34,"Once off, remove SD",1);
        gfx_text(1,45,"Unplug USB, power on",1);
    }
    else if (view == V_POWER) paint_power();
    else if (view == V_LOG62 && test88) {
        header("SELF TEST",test88!=3?"Wait":bad88?"Check":"Done");
        if(test88==3){
            gfx_text(1,12,bad88&1?"Save bank: check":"Save headers OK",1);
            gfx_text(1,23,bad88&16?"DSP: no reply":pcm88==15?"DSP OK  PCM 4/4":"DSP OK  PCM partial",1);
            gfx_text(1,34,kit_result89==3?"SD scan failed":kit_result89==2?"No DTKIT.DGT":kit_result89?"Kit invalid":bad88&12?"Part/SPI check":PULSE90?"Pulse 10 CRC OK":"Kit CRC OK",1);
        }
        gfx_text(1,45,"Studio > Live logs",1);
        gfx_text(1,56,"EXIT: back",1);
    }
    else if (view == V_LOG62) {
        extern unsigned dt_usb_cfg;
        char line[22]="Events: ";
        number(line+8,total62>64?64:total62);
        header("USB LOGS",dt_usb_cfg?"online":"offline");
        gfx_text(1,12,line,1);
        gfx_text(1,23,"Export on computer",1);
        gfx_text(1,34,"python3 bench.py logs",1);
        gfx_text(1,45,"Clears on power off",1);
        gfx_text(1,56,"EXIT: back",1);
    }
    else paint_home();
    if (power_fade) power_overlay();
}

/*----- XY pad ---------------------------------------------------------*/

// Auto-ranging: the raw span is learned from touches, so any ADC width works.
static uint32_t xy_min[2] = {0xffffffffu, 0xffffffffu}, xy_max[2];
static uint8_t xy_val[2], xy_dirty;
static unsigned scale_axis(unsigned a, uint32_t raw) {
    if (raw < xy_min[a]) xy_min[a] = raw;
    if (raw > xy_max[a]) xy_max[a] = raw;
    uint32_t span = xy_max[a] - xy_min[a];
    if (span < 32) return 128;
    uint32_t off = raw - xy_min[a];
    while (span > 0xffffffu) { span >>= 1; off >>= 1; }
    return off * 255u / span;
}
static void xy_move(uint32_t x, uint32_t y) {
    if (!xy_mode || xy_hold || developer || phase_io) return;
    xy_val[0] = scale_axis(0, x);
    xy_val[1] = 255 - scale_axis(1, y);
    xy_dirty = 1;
}
static void xy_task(void) {
    static unsigned divider;
    if ((++divider & 15) || !xy_dirty || !xy_mode || developer || phase_io) return;
    xy_dirty = 0;
    if(xy_mode==5){
        if(!effect64){gui_post("Menu: Touch FX");return;}
        if(!master_on){gui_post("Master FX off");return;}
        active64=1;touch64=systick_get();
        ft_set_module_param(0,0x3123,(effect64<<16)|(xy_val[1]<<8)|xy_val[0]);
        gui_post(names64[effect64]);return;
    }
    if(xy_mode==4){
        static unsigned prev,last;
        unsigned degree=xy_val[0]>>4,now=systick_get();
        if(prev!=degree+1||now-last>180)play63(degree,30+(xy_val[1]*97u/255),16);
        prev=degree+1;last=now;return;
    }
    if (xy_mode == 3) { part_set(sel, P_TONE, xy_val[0]); part_set(sel, P_SHAPE, xy_val[1]); }
    else {
        bus_set(xy_mode == 1 ? 1 : 7, xy_val[0]);
        bus_set(xy_mode == 1 ? 3 : 6, xy_val[1]);
    }
    char line[22];
    strcpy(line, "XY ");
    number(line + 3, xy_val[0]);
    strcat(line, " ");
    number(line + strlen(line), xy_val[1]);
    gui_post(line);
}

/*----- Host link ------------------------------------------------------*/

static unsigned fn_id(unsigned fn) {
    for (unsigned i = 0; i < NBTN; i++) if (btn_fn[i] == fn) return i;
    return 127;
}
void map_reply50(uint8_t *r) {
    r[7] = rec_id & 127;
    for (unsigned i = 0; i < 4; i++) r[8 + i] = fn_id(F_STOP + i) & 127;
    r[12] = roles[ROLE_PAN] & 127; r[13] = roles[ROLE_VALUE] & 127; r[14] = roles[ROLE_WET] & 127;
    r[15] = learned50 & 127; r[16] = learned50 >> 7;
    r[17] = target; r[18] = 0; r[19] = recmode50;
}
// Digitribe 51 commands: 3 bind button, 4 bind role, 5 read function table page.
void bind_reply51(uint8_t cmd, uint8_t a, uint8_t b, uint8_t *r) {
    if (cmd == 3) bind_button(a, b);
    else if (cmd == 4) bind_role(a, b);
    else {
        for (unsigned i = 0; i < 12; i++) { unsigned k = 12u * a + i; r[7 + i] = k < NBTN ? btn_fn[k] : 0; }
        return;
    }
    map_reply50(r);
}

/*----- Power ----------------------------------------------------------*/

static void off92(void){
        shutdown86 = 1;
        dev_lcd_set_backlight(0, 0, 0);
        gfx_clear();                              // fully faded: blank screen, then off
        transport(false);                         // 56: stops the sequencer too, not only the flag
        ft_set_module_param(0, DT_RUN, 0);
        dev_board_power_off();
}
static void power50(void) {
    static unsigned armed, down, stamp;
    unsigned now = systick_get();
    if (phase_io || sv_phase || UP_WRITING(up_phase)) { armed = down = 0; stamp = now; if (power_fade) { power_fade = 0; gui_dirty = 1; } return; }
    if (per_gpio_get_indexed(128)) {
        if (down) { down = 0; stamp = now; power_fade = 0; gui_post("Power off cancelled"); gui_dirty = 1; }
        if (now - stamp >= 250) armed = 1;
    } else if (!armed) stamp = now;
    else if (!down) { down = 1; stamp = now; power_fade = 1; gui_dirty = 1; }
    else if (now - stamp >= 2000) {
        armed = down = 0;
        off92();
    } else {
        // 55: the screen dissolves while the button is held (17 levels over 2 s).
        unsigned level = 1 + (now - stamp) * 16 / 2000;
        if (level != power_fade) { power_fade = level; gui_dirty = 1; }
    }
}

/*----- Callbacks ------------------------------------------------------*/

static void dsp_reply(uint16_t module, uint16_t id, int32_t value) {
    if(!module&&id==0x3104&&test88==2)pcm88=value&15;
    if(!module&&phase_io==TAKE72&&id==wait_io){reply72(id,(unsigned)value);return;}
    if(!module && id>=0x3124 && id<=0x3126){
        unsigned i=id-0x3124;
        ram64[i]=(unsigned)value;ramMask64|=1u<<i;
        record62(13+i,0,(unsigned)value>>8,value);
        if(i==1)record62(16,0,(unsigned)value>>24,(unsigned)value>>16);
        gui_dirty=1;return;
    }
    if (!module && id == V51_PEAK) {
        peak_view = value & 65535; clip_view = (uint32_t)value >> 16;
        if (view == V_MENU) gui_dirty = 1;
        return;
    }
    reply_io(module, id, value);
}

static void _tick_callback(void) {
    static unsigned peak_timer;
    if (native_enabled&&sync_mode!=1) native_step(tempo); else clock_task();
    for (unsigned p = 0; p < 16; p++) if (native_flash[p] && !--native_flash[p]) gui_dirty = 1;
    xy_task();
    if(active64&&!xy_hold&&systick_get()-touch64>180)off64();
    pq_tick();
    if (set_tempo_pending && pq_head == pq_tail) { set_tempo_pending = 0; set_tempo(tempo); }
    else if (slots_pending && pq_head == pq_tail) { slots_pending = 0; slots_send(); }
    else if (lfo_pending && pq_head == pq_tail) lfo_tick();
    if(pending63 && pq_head==pq_tail){
        unsigned i=80-pending63--;if(i>=64)send65(i-64);else send63(i/4,i%4);
    }
    lighting_tick();
    if (splash_ticks && --splash_ticks == 0) gui_dirty = 1;
    { static unsigned pw; if ((view == V_POWER || view == V_LOG62) && ++pw >= 250) { pw = 0; gui_dirty = 1; } }   // 59: live power screen
    if (phase_io) return;
    if (view == V_MENU && menu_at >= M_PEAK - 4 && menu_at <= M_PEAK + 4 && ++peak_timer >= 400) {
        peak_timer = 0; ft_get_module_param(0, V51_PEAK);
    }
    meter_tick();
    { extern unsigned dt_ext_bad; static uint8_t told;   // 60: no DSP image on the card
      if (dt_ext_bad && !told) { told = 1; gui_post("No sound: DGTEXT.BIN"); }
      // 93a1: DGTEXT.BIN was fine but the DSP chip never answered within 5 s (SPI link/hardware).
      else if (!dt_ext_bad && !told && !svc_dsp_ready()) { told = 1; gui_post("No sound: DSP no answer"); } }
}

static unsigned knob_known(unsigned i) {
    return i == KNOB_LEVEL || i == KNOB_PITCH || i == KNOB_RES || i == KNOB_EG || i == KNOB_MOD_DEPTH ||
           i == KNOB_ATTACK || i == KNOB_DECAY || i == KNOB_MOD_SPEED || i == roles[ROLE_PAN] || i == roles[ROLE_WET];
}

static const char *hint62;
static void _knob_callback(uint8_t index, uint8_t value) {
    if(sv_phase>=4)return;
    if (phase_io) return;
    if (setup_input(1, index)) return;
    hint62 = index == KNOB_DECAY ? "SHIFT: send" : index == KNOB_ATTACK ? "SHIFT: insert FX" : index == KNOB_PITCH ? "Step+SHIFT: all" : 0;
    if (g_menu_held) menu_used = true;
    if (developer) return;
    if(!edit_page&&!g_shift_held&&!g_menu_held&&(step_held<128||(recording&&running&&recmode50))){
        unsigned lane=index==KNOB_LEVEL?0:index==KNOB_ATTACK?1:index==KNOB_DECAY?2:index==KNOB_RES?3:4;
        if(lane<4){
            if(!part_locked(sel)){write66(step_held,lane,value>>1);gui_post_param(step_held<128?"Lock ":"Motion ",value>>1);}
            return;
        }
    }
    // 61: hold a step + PITCH = that step's note (C2..C6); + SHIFT = every step of the part.
    if (step_held < 128 && index == KNOB_PITCH && !g_menu_held) {
        if (part_locked(sel)) return;
        unsigned n = 36 + (value * 49u >> 8);
        char m[22];
        if (g_shift_held) { n = native_part_note(n); m[0] = 'P'; number(m + 1, sel + 1); strcat(m, " all steps "); }
        else { n = native_set_note(step_held, n); strcpy(m, "Step "); number(m + 5, step_held + 1); strcat(m, " note "); }
        note_name(m + strlen(m), n); gui_post(m); gui_dirty = 1;
        static unsigned heard;
        if (n != heard) { heard = n; preview73(n); }
        return;
    }
    if (!g_menu_held && !g_shift_held) {
        if (index == roles[ROLE_PAN]) { part_set(sel, P_PAN, value); gui_post_param("Pan ", value); return; }
        if (index == roles[ROLE_WET]) { xfade_set(value); return; }
    }
    if (g_shift_held && index == roles[ROLE_WET]) { if(!part_locked(sel)){part_set(sel,P_MIX,value);post_pct(" FX mix ",value,255);}return; }
    if (!knob_known(index)) {   // 56: spare far-right controls. 60: knob 7 = swing, the others = chance
        if (index == 7) { swing_set(value * 9u >> 8); return; }
        unsigned c = native_set_chance(sel, step_held, 5 + (value * 96u >> 8) / 5 * 5);
        char m[22]; if (step_held < 128) { strcpy(m, "Step "); number(m + 5, step_held + 1); } else { m[0] = 'P'; number(m + 1, sel + 1); }
        strcat(m, " chance "); pct(m + strlen(m), c, 100); gui_post(m); gui_dirty = 1; return;
    }
    if (g_menu_held) {
        switch (index) {
        case KNOB_LEVEL: { unsigned len = 1 + (value >> 1); native_length(len); gui_post_param("Length ", len); break; }
        case KNOB_PITCH: native_set_page(value >> 5); gui_post_param("Page ", (value >> 5) + 1); break;
        case KNOB_ATTACK: input_mode = (value * 3u) >> 8; ft_set_module_param(0, DT_INPUT, input_mode); gui_post_param("Input ", input_mode); break;
        case KNOB_DECAY: ft_set_module_param(0, DT_REPEAT, value >> 6); gui_post_param("Repeat ", value >> 6); break;
        case KNOB_MOD_SPEED: ft_set_module_param(0, DT_GAIN, value); ft_set_module_param(0, DT_GAIN + 1, value); gui_post_param("Input gain ", value); break;
        default: break;
        }
        return;
    }
    if (g_shift_held) {
        // 53: no part selection on knobs (too easy to touch by mistake).
        switch (index) {
        case KNOB_MOD_SPEED: set_tempo(80 + (value * 160u) / 255); gui_post_param("BPM ", tempo); break;
        case KNOB_ATTACK: part_set(sel, P_IFX, (value * IFX_N) >> 8); part_set(sel, P_IFXON, pp[sel][P_IFX] != 0); gui_post(ifx_names[pp[sel][P_IFX]]); break;
        case KNOB_DECAY: if(!part_locked(sel)){part_set(sel,P_SEND,value);post_pct(" Send ",value,255);}break;
        case KNOB_EG: if(!part_locked(sel)){part_set(sel,P_TONE,value);post_pct(" Cutoff ",value,255);}break;
        case KNOB_MOD_DEPTH: bus_set(2,value);post_pct(" Feedback ",value,255);break;
        default: break;
        }
        return;
    }
    static const uint8_t knobs[8] = {KNOB_PITCH, KNOB_LEVEL, KNOB_ATTACK, KNOB_DECAY, KNOB_RES, KNOB_EG, KNOB_MOD_SPEED, KNOB_MOD_DEPTH};
    static const uint8_t part_k[8] = {P_PITCH, P_LEVEL, P_ATTACK, P_DECAY, P_RES, P_SHAPE, P_RATE, P_DEPTH};
    static const char *const labels[8] = {"Pitch ", "Level ", "Attack ", "Decay ", "Resonance ", "Shape ", "Rate ", "Depth "};
    static const char *const bus[8] = {"Duck ", "Delay ", "Feedback ", "Room ", "Reese ", "FM fold ", "LP tone ", "Drive "};
    if(!edit_page && index==KNOB_EG && (synth63[sel][0]&28)){
        if(!part_locked(sel)){synth63[sel][3]=value;send63(sel,3);gui_post_param("Filter EG ",value);}
        return;
    }
    if (!edit_page && index == KNOB_MOD_SPEED) { lfo_set(LF_RATE, value); return; }
    if (!edit_page && index == KNOB_MOD_DEPTH) { lfo_set(LF_DEPTH, value); return; }
    for (unsigned k = 0; k < 8; k++) if (knobs[k] == index) {
        if (edit_page) { bus_set(k, value); gui_post_param(bus[k], value); }
        else if (!part_locked(sel)) { part_set(sel, part_k[k], value); gui_post_param(labels[k], value); }
        return;
    }
}

static void _encoder_callback(uint8_t index, uint8_t value) {
    if (shutdown86 || view==V_RETURN) return;
    if(sv_phase>=4)return;
    if (phase_io || !value) return;
    int d = (int8_t)value > 0 ? 1 : -1;
    if (setup_input(2, index)) return;
    if (g_menu_held) menu_used = true;
    if (developer) return;
    if (view == V_MENU || view == V_FX || view == V_HELP || view == V_SAVE) {
        bool move = index == roles[ROLE_VALUE];
        if (view == V_MENU) { if (move) menu_at = (menu_at + d + M_COUNT) % M_COUNT; else menu_change(menu_at, d); }
        else if (view == V_FX) { if (move) fx_at = (fx_at + d + X_COUNT) % X_COUNT; else fx_change(fx_at, d); }
        else if (view == V_HELP) help_at = (help_at + d + HELP_COUNT) % HELP_COUNT;
        else if (!sv_phase) {load_error62=0;save_sel = save_sel > 15 ? 0 : (save_sel + d + 16) & 15;}
        gui_dirty = 1;
        return;
    }
    if (fxtype_held && index == roles[ROLE_VALUE]) {   // 61r2: hold button 31 + VALUE = insert amount
        int v = (int)pp[sel][P_MIX] + 8 * d;
        part_set(sel, P_MIX, v < 0 ? 0 : v > 255 ? 255 : v); fxtype_used = 1; fx_post(); return;
    }
    if(index==ENCODER_OSC && step_held<128 && g_shift_held && pp[sel][P_ENGINE]==E_SAMPLE){
        if(part_locked(sel))return;
        unsigned v=sample73(step_held,d);
        if(v)gui_post_param("Step PCM ",v);else gui_post("PCM from part");
        gui_dirty=1;return;
    }
    if (index == ENCODER_OSC && step_held < 128 && !g_shift_held) {   // 61: hold a step + OSC = note +-1 semitone
        if (part_locked(sel)) return;
        unsigned n = native_set_note(step_held, native_step_note(sel, step_held) + d);
        char m[22] = "Step "; number(m + 5, step_held + 1); strcat(m, " note "); note_name(m + strlen(m), n);
        gui_post(m); gui_dirty = 1; preview73(n); return;
    }
    if (index == roles[ROLE_VALUE] && step_held < 128 && g_shift_held) {   // 93: hold a step + SHIFT + VALUE = trig condition
        if (part_locked(sel)) return;
        char m[22] = "Step "; number(m + 5, step_held + 1); strcat(m, " "); cond_name93(native_cond93(step_held, d), m + strlen(m));
        gui_post(m); gui_dirty = 1; return;
    }
    if (index == roles[ROLE_VALUE] && step_held < 128) {    // 56: hold a step + VALUE = chance
        if (part_locked(sel)) return;
        unsigned c = native_chance(step_held, d);
        char m[22] = "Step "; number(m + 5, step_held + 1); strcat(m, " chance "); number(m + strlen(m), c); strcat(m, "%");
        gui_post(m); gui_dirty = 1; return;
    }
    if (index == roles[ROLE_VALUE]) {
        if (g_shift_held) { part_set(sel, P_IFX, (pp[sel][P_IFX] + d + IFX_N) % IFX_N); part_set(sel, P_IFXON, pp[sel][P_IFX] != 0); gui_post(ifx_names[pp[sel][P_IFX]]); }
        else { set_tempo((int)tempo + d); gui_post_param("BPM ", tempo); }
        return;
    }
    if (g_shift_held) {
        if (index == ENCODER_OSC) { edit_page = !edit_page; gui_post(edit_page ? "Knobs: Master" : "Knobs: Part"); }
        else if (index == ENCODER_CUTOFF) { off64();xy_mode = (xy_mode + d + 6) % 6; gui_post(xy_names[xy_mode]); }
        else if (index == ENCODER_MOD) lfo_set(LF_WAVE, (lfo[sel][LF_WAVE] + d + LFO_WAVES) % LFO_WAVES);
        return;
    }
    switch (index) {
    case ENCODER_OSC: part_set(sel, P_ENGINE, (pp[sel][P_ENGINE] + d + E_COUNT) % E_COUNT); engine_post(sel); break;
    case ENCODER_CUTOFF: {   // 53: CUTOFF is the part's tone (filter cutoff); parts move with BACK/FORWARD
        int v = pp[sel][P_TONE] + 3 * d;
        if (part_locked(sel)) break;
        part_set(sel, P_TONE, v < 0 ? 0 : v > 255 ? 255 : v); post_pct(" Cutoff ", pp[sel][P_TONE],255);
        break;
    }
    case ENCODER_MOD: lfo_set(LF_DEST, (lfo[sel][LF_DEST] + d + LFO_DESTS) % LFO_DESTS); break;   // 56: MOD dial = LFO target
    default: {   // 60 rev2: the far-right spare dials = chance (owner: they turned swing); hold a step = that step
        static uint8_t part_ch[16];   // 0 = 100 %
        unsigned c;
        char m[22];
        if (step_held < 128) { c = native_chance(step_held, d); strcpy(m, "Step "); number(m + 5, step_held + 1); }
        else {
            int v = (part_ch[sel] ? part_ch[sel] : 100) + 5 * d;
            c = native_set_chance(sel, 255, v < 5 ? 5 : v > 100 ? 100 : v); part_ch[sel] = c;
            m[0] = 'P'; number(m + 1, sel + 1);
        }
        strcat(m, " chance "); pct(m + strlen(m), c, 100); gui_post(m); gui_dirty = 1;
        break;
    }
    }
}

static void developer_pad(unsigned pad) {
    if (g_shift_held && pad < 2) { meter_set(pad ? meter_enabled : !meter_enabled); return; }
    if (g_shift_held && pad == 15) {
        if (!running && !sync_mode) native_enabled ^= 1;
        gui_post(native_enabled ? "ARM sequencer" : "DSP sequencer"); return;
    }
    if (pad <= 2) { if (pad == 2 && !g_shift_held) gui_post("Shift to save"); else card_action(pad); }
    else if (pad == 3 && !running && !native_enabled) { sync_mode = (sync_mode + 1) % 3; gui_post_param("Sync ", sync_mode); }
    else if (pad == 4) { channel = (channel + 1) & 15; gui_post_param("MIDI ch ", channel + 1); }
    else if (pad >= 9 && pad <= 12) {
        unsigned lane = pad - 9;
        if (g_menu_held) { ft_set_module_param(0, 0x3103, 1 << lane); gui_post("Cleared"); }
        else if (g_shift_held) { ft_set_module_param(0, 0x3102, 4 + lane); gui_post("Capture R"); }
        else if (!running) import_pcm(lane);
        else { ft_set_module_param(0, 0x3102, lane); gui_post("Capture L"); }
    } else if (pad == 13) { ft_set_module_param(0, 0x3103, 15); gui_post("Samples clear"); }
    gui_dirty = 1;
}

static void _trigger_callback(uint8_t pad, uint8_t vel, bool state) {
    if(sv_phase>=4&&state)return;
    static uint16_t down;
    if (pad >= 16) return;
    unsigned bit = 1u << pad;
    if (state == !!(down & bit)) return;
    if (!state) { release63(pad); down &= ~bit; if (keys_down == pad + 1) keys_down = 0; if (step_held < 128 && (step_held & 15) == pad) step_held = 255; return; }
    down |= bit;
    if (phase_io) return;
    if (g_menu_held) menu_used = true;
    if (view == V_SETUP || view == V_LOG62 || view == V_RETURN) return;
    if (developer) { developer_pad(pad); return; }
    if (view == V_SAVE) {
        if (!sv_phase) { load_error62=0; save_sel = pad; gui_post(save_mode ? "WRITE to load" : "WRITE to save"); }
        return;
    }
    if (view == V_MENU || view == V_FX) { select_part(pad); audition(pad, native_lead_note(pad), vel); return; }
    if (mode_held) mode_used = 1;
    if (g_menu_held) {
        if (pad == 2 && !recording) {
            recmode50 = (recmode50 + 1) % 3;
            gui_post(recmode50 == 0 ? "Rec: Notes" : recmode50 == 1 ? "Rec: Motion" : "Rec: Notes+motion"); return;
        }
        unsigned r = native_pad(pad, 0, 1);
        if ((r >> 8) == 4) { padmode = (r & 1) ? PM_SCENES : PM_STEPS; gui_post(pad_names[padmode]); }
        else gui_post_param("Page ", (r & 255) + 1);
        return;
    }
    if (g_shift_held && padmode == PM_MUTE) {   // solo: everything else muted, again to release
        unsigned solo = 1;
        for (unsigned q = 0; q < 16; q++) if (native_muted(q) != (q != pad)) solo = 0;
        for (unsigned q = 0; q < 16; q++) if (native_muted(q) != (solo ? 0u : q != pad)) native_mute(q);
        gui_post(solo ? "Solo off" : "Solo"); gui_dirty = 1; return;
    }
    if (g_shift_held) { select_part(pad); gui_post_param("Part ", pad + 1); return; }
    switch (padmode) {
    case PM_PARTS: select_part(pad); audition(pad, native_lead_note(pad), vel); break;
    case PM_KEYS:
        keys_down = pad + 1;
        if (recording && running && recmode50 != 1) { if (!part_locked(sel)) native_note(pad, vel); }
        else play63(pad, vel, pad);
        break;
    case PM_MUTE: native_mute(pad); gui_post(native_muted(pad) ? "Muted" : "Unmuted"); break;
    case PM_SCENES: if(mode_held==F_PATSET&&pad<8){unsigned q=launch75(pad);gui_post_param(q?"Next bar ":"Pattern ",pad+1);gui_dirty=1;break;} native_scene(pad); record62(7,pad+1,pattern62()+1,running); gui_post_param(running?"Queued scene ":"Scene ", pad + 1); break;
    default:
        if (part_locked(sel)) break;
        if (recording && running && recmode50 != 1) { gui_post_param("Hit step ", native_note(pad, vel)); break; }
        {
            unsigned r = native_pad(pad, 0, 0);
            step_held = r & 127;
            char m[22] = "Step "; number(m + 5, (r & 127) + 1);   // 61: the step's note is shown
            strcat(m, (r >> 8) == 5 ? " on " : " off "); note_name(m + strlen(m), native_step_note(sel, r & 127));
            gui_post(m);
        }
        break;
    }
    gui_dirty = 1;
}

static void open_view(unsigned v) {
    if(sv_phase)return;
    view = v; developer = false;
    if (v == V_SAVE) {
        const char *m = save_scan();
        load_error62=!!m;
        record62(2,0,error62(m),reason);
        save_sel = 255;
        gui_post(m ? m : save_mode ? "Pick a slot to load" : "Pick a slot to save");
    }
    if (v == V_ASSIGN) gui_post("Press the button");
    gui_dirty = 1;
}

static void save_done(const char *msg, unsigned ok) {
    load_error62=!ok;
    if(sv_phase==SV_READ){
        if(ok && !sv_sounds_only){native_set_page(0);edit66(12,0);stored68=valid68=0;}
        record62(5,sv_slot+1,ok?(sv_sounds_only?2:1):0,pattern62()+1);
    }else record62(6,sv_slot+1,ok,ok?wr_mode:wr_reason);
    sv_phase = 0;
    gui_post(msg);
    if (ok && save_mode) view = V_HOME;
    gui_dirty = 1;
}

static void unmute_all(void) {
    for (unsigned q = 0; q < 16; q++) if (native_muted(q)) native_mute(q);
    gui_post("All unmuted");
}

static void part_step(int d) {
    char line[22];
    select_part((sel + d + 16) & 15);
    line[0] = 'P'; number(line + 1, sel + 1); strcat(line, " "); strcat(line, engine_names[pp[sel][P_ENGINE]]);
    gui_post(line);
}

static void button_function(unsigned fn, bool state, unsigned index) {
    static unsigned erase_at, erase_part, taps[2];
    if(view==V_RETURN&&fn!=F_SHIFT&&state){
        if(fn==F_RIGHT&&g_shift_held){
            if(!busy92()){off92();return;}
            gui_post("Busy - cancelled");
        }
        view=V_MENU;gui_dirty=1;return;
    }
    if (state && fn != F_SHIFT) {
        static const char *const hints[F_COUNT] = {
          [F_MENU]="Developer", [F_WRITE]="Load", [F_IFX]="FX page", [F_MUTE]="Unmute all",
          [F_NOTE_UP]="Octave up", [F_NOTE_DN]="Octave down", [F_FXTYPE]="Previous FX",
          [F_LEFT]="Prev page",[F_RIGHT]="Next page",[F_EXIT]="Lock",[F_AMPEG]="Undo engine",
          [F_SLOT_IFX]="All inserts",[F_SLOT_DLY]="All echoes"};
        hint62 = fn < F_COUNT ? hints[fn] : 0;
    }
    unsigned now = systick_get();
    // 55: PART ERASE asks first; WRITE confirms within 5 s, any other button cancels.
    if (erase_at && now - erase_at >= 5000) erase_at = 0;
    if (state && erase_at && fn != F_ERASE && fn != F_WRITE && fn != F_SHIFT) { erase_at = 0; gui_post("Erase cancelled"); return; }
    switch (fn) {
    case F_MENU:
        if (state && g_shift_held) {
            developer = !developer; view = developer ? V_DEV : V_HOME; g_menu_held = false;
            gui_post(developer ? "Developer" : "Performance"); break;
        }
        if (view == V_SETUP) { if (state) { view = V_HOME; gui_post("Setup ended"); } break; }
        if (state) { g_menu_held = true; menu_used = false; menu_down_at = now; }
        else if (g_menu_held) {
            g_menu_held = false;
            if (!menu_used && now - menu_down_at < 700 && !developer) view = view == V_MENU ? V_HOME : V_MENU;
        }
        break;
    case F_SHIFT:
        g_shift_held = state;
        if(state && step_held<128 && pp[sel][P_ENGINE]==E_SAMPLE)gui_post("OSC: Step PCM");
        else if (state && !erase_at && view == V_HOME) gui_post((char *)(hint62 ? hint62 : "MENU: Developer"));
        if (state && view == V_SETUP) { gui_post("Skipped"); setup_next(); }
        break;
    case F_PLAY:
        if (!state || sv_phase) break;
        if (sync_mode == 1) { incoming_stop(0, 0, 0); gui_post("External clock"); break; }
        transport(!running);
        gui_post(running ? "Play" : "Pause");
        break;
    case F_STOP:
        if (!state) break;
        if (running || recording) {
            transport(false);
            recording = false; ft_set_module_param(0, DT_RECORD, 0);
            gui_post("Stopped");
        } else ft_set_module_param(0, V51_MASTER, 0x100);  // silence tails, no new text
        break;
    case F_REC:
        if (!state) break;
        if (g_menu_held) { scope = (scope + 1) % 4; ft_set_module_param(0, DT_SCOPE, scope); gui_post_param("Rec scope ", scope); }
        else {
            recording = !recording;
            ft_set_module_param(0, DT_RECORD, recording && (!native_enabled || recmode50));
            gui_post(recording ? "REC armed" : "REC off");
        }
        break;
    case F_IFX:
        if (!state) break;
        if (g_shift_held) { open_view(V_FX); break; }
        part_set(sel, P_IFXON, !pp[sel][P_IFXON]);
        if (pp[sel][P_IFXON] && !pp[sel][P_IFX]) part_set(sel, P_IFX, 7);
        gui_post(pp[sel][P_IFXON] ? "Insert FX on" : "Insert FX off");
        break;
    case F_MFX:
        if (state && g_shift_held) open_view(V_FX);
        else if (state) master50(!master_on);
        break;
    case F_HOLD:
        if (state) { xy_hold = !xy_hold; gui_post(xy_hold ? "XY hold on" : "XY hold off"); }
        break;
    case F_EXIT:
        if (!state) break;
        if (g_shift_held) { lock_toggle(1); break; }
        if (sv_phase) break;
        if (view == V_FX || view == V_HELP || view == V_ASSIGN || view == V_POWER || view == V_LOG62) { view = V_MENU; break; }
        developer = false; view = V_HOME;
        break;
    case F_LEFT: case F_RIGHT: case F_PREV: case F_NEXT: {
        int d = fn == F_RIGHT || fn == F_NEXT ? 1 : -1;
        if (!state) break;
        if (view == V_MENU) menu_change(menu_at, d);
        else if (view == V_FX) fx_change(fx_at, d);
        else if (view == V_HELP) help_at = (help_at + d + HELP_COUNT) % HELP_COUNT;
        else if (view == V_SAVE) { if (!sv_phase) {load_error62=0;save_sel = save_sel > 15 ? 0 : (save_sel + d + 16) & 15;} }
        else if (g_shift_held && padmode == PM_KEYS) { int o = (int)octave + d; octave = o > 8 ? 8 : o < 1 ? 1 : o; gui_post_param("Octave ", octave); }
        else if (g_shift_held) { native_set_page(native_page() + d); gui_post_param("Page ", native_page() + 1); }
        else part_step(d);   // 53: BACK/FORWARD always change the part
        break;
    }
    case F_TAP:
        if (!state) break;
        if (taps[1] && now - taps[1] < 2000) {
            unsigned interval = (taps[0] && now - taps[0] < 4000) ? (now - taps[0]) / 2 : now - taps[1];
            if (interval) set_tempo(60000 / interval);
            gui_post_param("Tap BPM ", tempo);
        }
        taps[0] = taps[1]; taps[1] = now;
        break;
    case F_TRIG: case F_SEQ: case F_KEYS: case F_MUTE: case F_PATSET:
        if (!state) {
            // Held mode button used with pads: go back to the previous pad mode.
            if (mode_held == fn && mode_used) { padmode = mode_prev; native_set_scenes(padmode == PM_SCENES); gui_post(pad_names[padmode]); }
            if (mode_held == fn) mode_held = 0;
            break;
        }
        if (fn == F_MUTE && g_shift_held) { unmute_all(); break; }
        mode_prev = padmode; mode_held = fn; mode_used = 0;
        padmode = fn == F_TRIG ? PM_PARTS : fn == F_SEQ ? PM_STEPS : fn == F_KEYS ? PM_KEYS : fn == F_MUTE ? PM_MUTE : PM_SCENES;
        native_set_scenes(padmode == PM_SCENES);
        gui_post(pad_names[padmode]);
        break;
    case F_UNMUTE: if (state) unmute_all(); break;
    case F_SOLO: if (state) { mode_prev = padmode; padmode = PM_MUTE; g_shift_held = true; _trigger_callback(sel, 100, true); _trigger_callback(sel, 0, false); g_shift_held = false; padmode = mode_prev; } break;
    case F_FXPAGE: if (state) open_view(view == V_FX ? V_HOME : V_FX); break;
    case F_LIGHTS: if (state) { light_mode = light_mode == 3 ? 0 : 3; gui_post(light_mode ? "Lights off" : "Lights on"); } break;
    case F_LOCK: if (state) lock_toggle(1); break;
    case F_SAVE: case F_LOAD: if (state && !sv_phase) { save_mode = fn == F_LOAD; open_view(V_SAVE); } break;
    case F_UNDO:
        if (state) { unsigned b = prev_engine[sel]; part_set(sel, P_ENGINE, b); engine_post(sel); }
        break;
    case F_JUMP:
        if (state) { native_set_page(native_page() + 1); gui_post_param("Page ", native_page() + 1); }
        break;
    case F_ERASE:
        if (!state || part_locked(sel)) break;
        {
            char line[22] = "Erase P";
            number(line + 7, sel + 1); strcat(line, "? WRITE=yes");
            erase_at = now ? now : 1; erase_part = sel; gui_post(line);
        }
        break;
    case F_PAGE1: case F_PAGE2:   // 56: four pages, buttons 11 / 15 step down / up
        if (state) { native_set_page(native_page() + (fn == F_PAGE2 ? 1 : 7)); gui_post_param("Page ", native_page() + 1); }
        break;
    case F_SLOT_IFX: case F_SLOT_DLY:   // 60: two effects per part (buttons 28 / 29)
        if (state) slot_toggle(fn - F_SLOT_IFX, g_shift_held);
        break;
    case F_NOTE_DN: case F_NOTE_UP: {   // 61r2: buttons 4 / 5: held step = its note, else the whole part, -/+ 1 semitone
        if (!state || part_locked(sel)) break;
        int d = fn == F_NOTE_UP ? 1 : -1;
        if (g_shift_held) d *= 12;                     // SHIFT = one octave
        char m[22];
        unsigned n;
        if (step_held < 128) {
            n = native_set_note(step_held, (unsigned)((int)native_step_note(sel, step_held) + d));
            strcpy(m, "Step "); number(m + 5, step_held + 1); strcat(m, " note ");
        } else {
            n = native_part_shift(d);
            m[0] = 'P'; m[1] = 0; number(m + 1, sel + 1); strcat(m, " notes ");
        }
        note_name(m + strlen(m), n); gui_post(m); preview73(n);
        break;
    }
    case F_FXTYPE:   // 61r2: button 31 = next insert effect of the part (SHIFT = previous); hold it + VALUE = amount
        // The type changes on release, and only if VALUE was not turned while 31 was held.
        if (state) { fxtype_held = 1; fxtype_used = 0; if (!part_locked(sel)) fx_post(); break; }
        fxtype_held = 0;
        if (fxtype_used || part_locked(sel)) break;
        {
            unsigned k = 0, t;
            while (k < IFX_N && ifx_cycle[k] != pp[sel][P_IFX]) k++;
            t = ifx_cycle[(k + (g_shift_held ? IFX_N - 1 : 1)) % IFX_N];
            part_set(sel, P_IFX, t); part_set(sel, P_IFXON, t != 0);
            fx_post();
        }
        break;
    case F_CHANCE:   // 60: button 30, chance on / off (off = every step plays). 93: SHIFT + 30 held = FILL
        if (state && g_shift_held) { fill93 = 1; native_fill93(1); gui_post("Fill"); break; }
        if (!state && fill93) { fill93 = 0; native_fill93(0); gui_post("Fill off"); break; }
        if (state) { chance_on = native_chance_toggle(); gui_post(chance_on ? "Chance on" : "Chance off"); gui_dirty = 1; }
        break;
    case F_WRITE:
        if (state && erase_at) {
            erase_at = 0;
            if (erase_part != sel || part_locked(sel)) { gui_post("Erase cancelled"); break; }
            native_erase(sel); gui_post("Part erased"); break;
        }
        if (!state || sv_phase) break;
        if (view == V_SAVE && ask94) { if (busy92()) gui_post("Stop first"); else if (g_shift_held) { sv_phase = 7; gui_post("Creating, wait"); } else gui_post("SHIFT+WRITE: create"); break; }   // 95: stopped only; 7 = paint first
        if (view == V_SAVE && save_sel < 16) {
            if(!save_mode && g_shift_held){save_mode=1;open_view(V_SAVE);break;}
            const char *m = save_mode ? load_begin(save_sel, g_shift_held) : save_begin(save_sel);
            load_error62=!!m;
            record62(save_mode?3:4,save_sel+1,error62(m),save_mode && g_shift_held);
            if (m) gui_post(m); else gui_post(save_mode ? "Loading" : "Saving");
        } else if (view == V_SAVE) gui_post("Pick a pad first");
        else { save_mode = g_shift_held; open_view(V_SAVE); }
        break;
    case F_LPF: case F_HPF: case F_BPF: {
        if (fn == F_BPF && (g_shift_held || !state)) { ft_set_module_param(0, 0x3101, state); break; }
        if (!state) break;
        if(part_locked(sel))break;
        unsigned t=fn-F_LPF+1,old=(synth63[sel][0]>>2)&7;
        unsigned type=old==t?t+3:old==t+3?0:t;
        synth63[sel][0]=(synth63[sel][0]&~28)|(type<<2);
        send63(sel,0);gui_post(filters63[type]);
        break;
    }
    case F_AMPEG:
        if (!state) break;
        if (g_shift_held) { button_function(F_UNDO, true, index); break; }
        part_set(sel, P_ENGINE, (pp[sel][P_ENGINE] + 1) % E_COUNT); engine_post(sel); audition(sel, native_lead_note(sel), 100);
        break;
    default:
        if (state) gui_post_param("Free btn: Menu>Assign ", index);
        break;
    }
    gui_dirty = 1;
}

static void _button_callback(uint8_t index, bool state) {
    if (shutdown86) return;
    if (state && index == 13 && splash_ticks && splash_ticks <= 4000) {
        splash_ticks = 0;
        gui_dirty = 1;
        return;
    }
    if (phase_io && state) {
        if(index<NBTN && btn_fn[index]==F_WRITE){record62(9,0,phase_io,0);gui_post("Wait for samples");}
        return;
    }
    unsigned fn = index < NBTN ? btn_fn[index] : F_NONE;
    if (state && sv_phase && fn!=F_STOP)return;
    if (state && view == V_SETUP && fn != F_MENU && fn != F_SHIFT && fn != F_PLAY) { setup_input(0, index); return; }
    if (state && view == V_ASSIGN && fn != F_MENU && fn != F_SHIFT && fn != F_PLAY) {
        if (fn == F_EXIT) { view = V_MENU; gui_post("Not assigned"); }
        else { bind_button(index, assign_fn); gui_post_param("Assigned to btn ", index); view = V_MENU; }
        gui_dirty = 1;
        return;
    }
    if (g_menu_held && fn != F_MENU && state) menu_used = true;
    button_function(fn, state, index);
}

/*----- Init and run ----------------------------------------------------*/

t_status app_init(void) {
    if (!native_init()) return ERROR;
    record62(1,0,1,0);restore63(0);
    memcpy(pp, part_defaults, sizeof pp);
    memcpy(btn_fn, btn_default, sizeof btn_default);  // owner's E2S, Setup run of 14 Dec 2026
    for (unsigned q = 0; q < 16; q++) memcpy(lfo[q], lfo_default, 4);
    lfo_pending = 0xffff;
    memset(led_sent, 2, sizeof led_sent);
    ft_register_panel_callback(KNOB_EVENT, _knob_callback);
    ft_register_panel_callback(ENCODER_EVENT, _encoder_callback);
    ft_register_panel_callback(BUTTON_EVENT, _button_callback);
    ft_register_panel_callback(TRIGGER_EVENT, _trigger_callback);
    ft_register_tick_callback(0, _tick_callback);
    ft_register_dsp_callback(MSG_TYPE_SYSTEM, SYSTEM_PROFILE, _profile_callback);
    ft_register_panel_callback(XY_PAD_EVENT, xy_move);
    register_clock();
    ft_register_dsp_callback(MSG_TYPE_MODULE, MODULE_PARAM_VALUE, dsp_reply);
    dev_lcd_set_backlight(0, 1, 1);   // 59: cyan by default
    gfx_clear();
    for (unsigned y = 0; y < 64; y++) for (unsigned x = 0; x < 128; x++)
        if (splash_art[x + 128 * (y >> 3)] & (1u << (y & 7))) gfx_pixel(x, y, 1);
    gfx_text(52, 56, "build 93a1", 1);
    gui_post("Tap MENU for menu");
    return SUCCESS;
}

extern _Bool svc_dsp_ready(void);
static unsigned boot_slot62, boot_time62;
static void samples62(void) {
    if(boot_slot62>=5)return;
    if(!boot_time62)boot_time62=systick_get()|1;
    if((int32_t)(systick_get()-boot_time62)>20000 || running || recording || sv_phase || up_phase || view!=V_HOME){
        boot_slot62=5;auto62=0;return;
    }
    if(phase_io || !svc_dsp_ready())return;
    if(use83&&loaded62!=boot_slot62){boot_slot62=5;gui_post("Kit incomplete");return;}
    if(boot_slot62<4){auto62=1;import_pcm(boot_slot62++);if(!phase_io){auto62=0;if(PULSE90||kit83||!fs_ok)boot_slot62=5;}return;}
    if(use83&&loaded62==4){record62(8,0,4,10);gui_post(PULSE90?"Pulse 10 ready":"Kit 10 ready");boot_slot62=5;return;}
    char msg[]="Samples 0/4";msg[8]+=loaded62;record62(8,0,loaded62,0);gui_post(msg);boot_slot62=5;
}
#include "check88.h"
void app_run(void) { if(shutdown86)return; if(test88==1||test88==2)check88(); rescue_task68(); samples62(); if(phase_io==MEDIA74)pump74();else if(phase_io==TAKE72)pump72();else pump_io(); if(sv_phase==6){const char *m=make94();sv_phase=0;open_view(V_SAVE);ask94=0;gui_post(m);}else if(sv_phase==5)pump70();else if(sv_phase==4)pump69();else save_pump(); update_pump(); paint(); power50(); }

// Command 14. Read only the mapped save file. One sector cached per 64 requests.
unsigned backup62(unsigned index,uint8_t *out) {
    lastRead68=systick_get();
    static uint8_t cache[512] __attribute__((section(".dtbank")));
    static unsigned expected;
    if(index>=SAVE_BYTES/8 || running || recording || phase_io || sv_phase ||
        UP_WRITING(up_phase) || up_phase==UP_RECV) return 1;
    if(index==0 && save_scan())return 2;
    if(!save_ready)return 2;
    if(!(index&63) || index!=expected){
        if(!block_read(save_lba(index>>6),cache))return 3;
    }
    expected=index+1;
    for(unsigned k=0;k<8;k++){
        unsigned v=cache[8*(index&63)+k];
        out[k]=v&127;out[8+k/7]|=(v>>7)<<(k%7);
    }
    return 0;
}

// Command 15 uses the existing 23-byte SysEx reply. Freeze once, then page by token.
unsigned logs62(unsigned index,unsigned token,uint8_t *r){
    extern unsigned dt_usb_cfg,dt_usb_resets;
    extern volatile unsigned dt_spi_fault;
    uint8_t head[8];
    const uint8_t *p=head;
    if(index==0){
        if(token)return 1;
        token62=token62%127+1;
        count62=total62<64?total62:64;
        for(unsigned i=0;i<count62;i++)export62[i]=events62[(total62-count62+i)&63];
        head[0]=1;head[1]=count62;head[2]=total62>64;head[3]=dt_usb_cfg;
        head[4]=dt_usb_resets;head[5]=dt_spi_fault;head[6]=pattern62()+1;
        head[7]=(!!running) | (!!recording<<1) | (!!svc_dsp_ready()<<2) | (!!phase_io<<3) | (!!sv_phase<<4);
    }else{
        if(!token || token!=token62 || index>count62)return 2;
        p=(const uint8_t*)&export62[index-1];
    }
    r[9]=token62;
    for(unsigned i=0;i<8;i++){r[10+i]=p[i]&127;r[18+i/7]|=(p[i]>>7)<<(i%7);}
    return 0;
}

// Studio v1. One acknowledged parameter at a time. No SD writes.
void editor80(const uint8_t *q,uint8_t *r){
    unsigned op=q[6],p=q[7],k=q[8],v=q[9]+128u*q[10],sum=0;
    for(unsigned i=0;i<13;i++)sum+=q[i];
    memset(r+8,0,12);
    r[9]=1; r[10]=p; r[11]=k; r[14]=P_COUNT; r[15]=E_COUNT; r[16]=4;
    if((sum&127)||q[5]!=1||op>4||p>=16||k>=P_COUNT||v>255){r[8]=1;return;}
    if(op==2)return;
    if(phase_io||sv_phase||UP_WRITING(up_phase)||up_phase==UP_RECV){r[8]=2;return;}
    if(op==1||op==3){
        if(lock_mask&(1u<<p)){r[8]=3;return;}
        if(!svc_dsp_ready()||pq_head!=pq_tail){r[8]=2;return;}
        if(op==3){if(v>10){r[8]=1;return;}if(running||recording){r[8]=2;return;}assign81(p,v);}else{
        if((k==P_ENGINE&&v>=E_COUNT)||(k==P_IFX&&v>=IFX_N)||(k==P_IFXON&&v>1)){r[8]=1;return;}
        part_set(p,k,v);
        }
    }
    r[12]=pp[p][k]&127;r[13]=pp[p][k]>>7;r[17]=pp[p][P_ENGINE];r[18]=(lock_mask>>p)&1;r[19]=IFX_N;
    if(op>=3){r[12]=hit81(p);r[13]=0;}
}
