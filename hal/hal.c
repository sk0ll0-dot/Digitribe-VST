// SPDX-License-Identifier: AGPL-3.0-or-later
#include "hal.h"
#include "dev_lcd.h"
#include "freetribe.h"
#include "module.h"
#include "per_gpio.h"

t_hal hal;

/*----- Time -----------------------------------------------------------*/

static uint32_t now_ms;

uint32_t systick_get(void) { return now_ms; }

// The app only ever asks for divisor 0: every millisecond.
void ft_register_tick_callback(uint32_t divisor, void (*callback)(void)) {
    (void)divisor;
    hal.tick = callback;
}

/*----- DSP link -------------------------------------------------------*/

// On the machine this is a serial link to a second chip. Writes go straight to
// the engine. A read takes the value now, in order with the writes around it,
// and the reply arrives in the next millisecond: the app sends the request
// first and only then starts waiting for the answer.
static struct { uint16_t module, param; int32_t value; } replies[64];
static unsigned reply_count;

void ft_set_module_param(uint16_t module, uint16_t param, int32_t value) {
    (void)module;  // there is only one
    module_set_param(param, value);
}

void ft_get_module_param(uint16_t module, uint16_t param) {
    if (reply_count == sizeof replies / sizeof *replies) return;  // lost, as on a full link
    // Hardware registers of the DSP's memory controller, shown on the Power page.
    int32_t value = param >= 0x3124 && param <= 0x3126 ? 0 : module_get_param(param);
    replies[reply_count].module = module;
    replies[reply_count].param = param;
    replies[reply_count++].value = value;
}

void ft_register_dsp_callback(uint8_t msg_type, uint8_t msg_id, void *callback) {
    if (msg_type == MSG_TYPE_MODULE && msg_id == MODULE_PARAM_VALUE)
        hal.param_reply = (void (*)(uint16_t, uint16_t, int32_t))callback;
    if (msg_type == MSG_TYPE_SYSTEM && msg_id == SYSTEM_PROFILE)
        hal.profile = (void (*)(uint32_t, uint32_t))callback;
}

bool svc_dsp_ready(void) { return true; }
void svc_dsp_get_profile(void) {}  // never answered: the load meter says "DSP no data"

// Same order as the firmware's kernel loop: replies, then the tick.
void hal_tick(void) {
    now_ms++;
    // A reply can trigger new requests. Those wait for the next millisecond.
    unsigned n = reply_count;
    for (unsigned i = 0; i < n; i++)
        if (hal.param_reply)
            hal.param_reply(replies[i].module, replies[i].param, replies[i].value);
    for (unsigned i = n; i < reply_count; i++) replies[i - n] = replies[i];
    reply_count -= n;
    if (hal.tick) hal.tick();
}

/*----- Panel ----------------------------------------------------------*/

void ft_register_panel_callback(t_panel_event event, void *callback) {
    if ((unsigned)event <= HELD_BUTTONS_EVENT) hal.panel[event] = callback;
}

void ft_set_led(t_led_index led, uint8_t brightness) {
    if ((unsigned)led < LED_COUNT) hal.led[led] = brightness;
}

uint8_t *svc_display_frame(void) { return hal.screen; }

void dev_lcd_set_backlight(bool red, bool green, bool blue) {
    hal.backlight = red | green << 1 | blue << 2;
}

// The app only reads pin 128, the power button. High = not pressed.
bool per_gpio_get_indexed(uint8_t pin) { (void)pin; return true; }

/*----- MIDI -----------------------------------------------------------*/

void ft_register_midi_callback(event_type event, t_midi_event_callback callback) {
    if ((unsigned)event < EVT_MAX) hal.midi[event] = callback;
}

// MIDI output (DIN and USB) is not connected.
void svc_midi_send_byte(uint8_t byte) { (void)byte; }
void usb67(unsigned status, unsigned a, unsigned b) { (void)status; (void)a; (void)b; }

/*----- Variables the app reads from parts that are not built ----------*/

// Shown on the Power and USB log pages. All zero: no USB, no faults.
unsigned dt_usb_phase, dt_usb_bus, dt_usb_setups, dt_usb_cfg, dt_usb_phyup;
unsigned dt_usb_last, dt_usb_how, dt_usb_resets;
char dt_usb_hist[11] = "----------";
uint8_t dt_panel_unknown[8][5], dt_panel_n;
uint16_t dt_panel_count[8];
volatile unsigned dt_spi_fault;

// DSP image on the SD card: not needed, the engine is linked in.
unsigned dt_ext_bad;
const unsigned dt_ext_len = 0, dt_ext_crc = 0;
