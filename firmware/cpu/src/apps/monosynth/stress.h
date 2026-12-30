// SPDX-License-Identifier: AGPL-3.0-or-later
// First read after arming drains the peak accumulated while idle.
static bool meter_late, meter_enabled, meter_drain, meter_pending;
static unsigned meter_max, meter_ticks;

static void meter_set(bool on) {
    meter_late=false;
    meter_enabled = on;
    meter_max = meter_ticks = 0;
    meter_pending = false;
    meter_drain = true;
    gui_print(1,55,on ? "DSP waiting      " : "                 ");
}

static void meter_tick(void) {
    if (!meter_enabled || ++meter_ticks < 200) return;
    if (meter_pending) {
        if (meter_ticks < 1000) return;
        gui_print(1,55,"DSP no data      ");
        meter_drain = true;
    }
    meter_ticks = 0;
    meter_pending = true;
    svc_dsp_get_profile();
}

static void meter_digits(char *p, unsigned n) {
    p[2] = '0'+n%10;
    if (n>=10) p[1] = '0'+n/10%10;
    if (n>=100) p[0] = '0'+n/100;
}

static void _profile_callback(uint32_t period, uint32_t cycles) {
    if (!meter_pending || !meter_enabled) return;
    meter_pending = false;
    bool late=period>>31;
    bool guarded=period&0x40000000u;
    period&=0x3fffffffu;
    if (!period || period>10000000u) {
        gui_print(1,55,"DSP no data      ");
        return;
    }
    if (meter_drain) {
        meter_drain = false;
        return;
    }
    unsigned load = cycles>42949672u ? 999 : cycles*100u/period;
    if (load>999) load=999;
    if (load>meter_max) meter_max=load;
    char line[]="DSP    % MAX   % ";
    meter_digits(line+4,load);
    meter_digits(line+12,meter_max);
    if (meter_max>=100) line[16]='!';
    if(late)meter_late=true;
    if(meter_late)line[16]='L';
    if(guarded)line[16]='G';
    gui_print(1,55,line);
}
