// SPDX-License-Identifier: AGPL-3.0-or-later
// Digitribe 53 sound engine. Sixteen shared render slots with per-part polyphony.
// 53: resonant SVF (bass, lead, acid, stab), Acid and Stab engines, glide, accent,
// hat choke, per-part send bus to the master delay/room.
// Q15 audio, 32-bit integer only, no division in the per-sample path.
// Included by monosynth.c after insert_fx(), pool and clamp16().
#define V51_TABLES
#include "engine51.h"

typedef struct {
    uint32_t ph, ph2, ph3, lfo;   // oscillator phases
    int32_t env;                  // Q30 amplitude envelope
    int32_t penv;                 // Q15 pitch / index envelope
    int32_t f1, f2, f3;           // filter states
    int32_t ifx;                  // insert FX state
    uint32_t inc, pos, rate;      // pitch increment, sample position Q16, sample rate Q16
    uint32_t cur, inc2, inc3;     // glide position, chord increments
    unsigned accent;
    int32_t fq;                   // SVF coefficient, refreshed every 8 samples
    unsigned hold, count, vel, attacking, fast;
    uint32_t lfo_inc;             // 54: LFO step, computed at trigger time
    uint8_t slot, note, adsr, key;
    int32_t low[2],band[2];
    int32_t fxlo,fxbp,fxenv,fxhold;
    unsigned fxphase,fxcount,tap;
    uint8_t sm[5];                // 93: smoothed knob values (no zipper noise)
} Voice51;

static Voice51 v51[16];
static uint8_t owner63[16],cfg63[16][5]; // flags: poly-1 | filter<<2 | ADSR<<5, sustain, release, EG, reserved
static uint32_t age63[16],clock63;
static uint8_t pp51[16][P_COUNT];
static unsigned v51_active, lim51 = 1, lim_env51, lim_gain51 = 32768, lim_tick51;
static unsigned pending92;
static uint8_t want92[16][2];
static unsigned peak51, clips51, cap51 = 16;
static int32_t vmid51, vside51, vsend51;
// 56: per-part FX slots (bit = part): delay send, room send, master drive/tone.
// All on = build 55 sound. mix51: master dry/wet, 128 = both full (build 55).
static uint16_t fxd51 = 0, fxr51 = 0, fxm51 = 0xffff;   // 61r2: Echo off per part until switched on
// 61r2: kick duck. A kick/tek hit pulls every other part down by duck51/256 (default 50 %),
// 3 ms attack, 20 ms hold, ~150 ms release. Applied once per 16-sample block as a level scale.
static int32_t duck51 = 128, sc51, sc_hold51;
static int32_t xf51 = 128;   // 59: A/B crossfader, parts 1-8 = A, 9-16 = B; 128 = both full
static int32_t vroom51, vclean51, mix51 = 128;
static uint32_t noise51 = 22222;
// 56: one LFO per part for every engine: destination, rate, depth, wave (lfo51[part][0..3]).
// Applied once per 16-sample block to the block's copy of the part settings, so it
// costs nothing per sample. Depth 0 or destination Off = build 55 sound.
enum { L_OFF, L_PITCH, L_TONE, L_LEVEL, L_PAN, L_RES, L_SHAPE, L_DECAY, L_SEND, L_MIX, L_PWM, L_COUNT };
static const uint8_t lfo_param51[L_COUNT] = {0, P_PITCH, P_TONE, P_LEVEL, P_PAN, P_RES, P_SHAPE, P_DECAY, P_SEND, P_MIX};
static uint8_t lfo51[16][4] = {{0, 0, 0, 0}};
static uint32_t lfo_ph51[16];
static int32_t lfo_sh51[16];
static uint32_t lfo_rnd51 = 77777;

// Sixteen render ticks per block. Split costly voices into two 8-sample jobs.
static uint8_t plan63[16],run63[16],work63[16];
static unsigned jobs63,live63,dirty63,offset63,span63,modmask63;
static int32_t mod63[16];
static void v51_clear(void);
__attribute__((noinline)) static void v51_init(void) {
    unsigned i, k;
    for (i = 0; i < 16; i++) {
        for (k = 0; k < P_COUNT; k++) pp51[i][k] = part_defaults[i][k];
        owner63[i]=i; v51[i].slot=i;
        cfg63[i][0]=0;cfg63[i][1]=160;cfg63[i][2]=80;cfg63[i][3]=128;
        v51[i].env = v51[i].attacking = v51[i].hold = 0;
    }
    live63=jobs63=dirty63=modmask63=0;
    pending92=0; v51_active = 0; lim51 = 1; lim_env51 = 0; lim_gain51 = 32768; cap51 = 16;
    peak51 = clips51 = 0;
    v51_clear();
}

// 61r2: soft saturation curve f(v) = v - 4v^3/27 on |v| <= 1.5, +-1 outside (Q15 in, Q15 out).
static inline int32_t v51_curve(int32_t w) {
    int32_t neg = w < 0;
    if (neg) w = -w;
    if (w > 49151) w = 49151;
    int32_t h = w >> 1, w2 = (h * h) >> 13, w3 = (w2 * h) >> 14;   // w^3 >> 30 inside 32 bits
    w -= (w3 * 4855) >> 15;
    if (w > 32767) w = 32767;
    return neg ? -w : w;
}
// Saturator: drive 1x..9x, a little asymmetry (even harmonics, warmth), DC removed, output
// level compensated so more drive is fatter, not just louder.
static unsigned curve68;
__attribute__((noinline)) static int32_t v51_sat(int32_t x, unsigned drive, int32_t *mem) {
    int32_t u = (x * (int32_t)(32 + drive)) >> 5;
    int32_t y = v51_curve(u + 1600) - v51_curve(1600);
    if(curve68==1)y=v51_curve(u+u/2);
    if(curve68==2)y=clamp16(u);
    if(curve68==3)y=sine_q15((uint32_t)u<<15);
    *mem += (y - *mem) >> 9;              // DC follower
    y -= *mem;
    return clamp16((y * (int32_t)(320 - (drive >> 1))) >> 8);
}

#include "fx64.h"
static int32_t fx51(unsigned code, int32_t *mem, int32_t x) {
    int32_t mix = code & 255, y = x;
    switch (code >> 8) {
    case 1: y = clamp16(x * 5); break;
    case 2: y = x * 3;
        if (y > 32767) y = 65534 - y;
        if (y < -32767) y = -65534 - y;
        y = clamp16(y);
        break;
    case 3: y = (x / 2048) * 2048; break;
    case 4: case 5:
        *mem += (x - *mem) >> 4;
        y = (code >> 8) == 4 ? *mem : clamp16(x - *mem);
        break;
    case 7: return v51_sat(x, mix, mem);   // 61r2: saturator, MIX = drive
    case 6: y = x < 0 ? -x : x; y = (y * 3) >> 1;
        *mem += (y - *mem) >> 8;
        y = clamp16(y - *mem); break;
    default: return x;
    }
    return x + (((y - x) * mix) >> 8);
}

__attribute__((noinline)) static uint32_t v51_note_inc(unsigned part, unsigned note) {
    int n = (int)note + (((int)pp51[part][P_PITCH] - 128) * 24) / 128;
    switch (pp51[part][P_ENGINE]) {
    case E_KICK: n -= 5; break;      // note 36 -> 49 Hz
    case E_SNARE: n += 17; break;    // note 36 -> 175 Hz
    case E_HAT: n += 48; break;      // metal base around 1 kHz
    case E_CLAP: break;
    case E_LEAD: case E_PLUCK: n += 12; break;
    case E_ACID: n -= 12; break;
    case E_TEK: n -= 5; break;       // 61: same base as the kick
    case E_DRONE: n -= 12; break;    // 61: note 60 = C3 drone
    default: break;
    }
    if (n < 0) n = 0;
    if (n > 127) n = 127;
    return NOTE_INC((unsigned)n);
}

static unsigned cost63(unsigned part){
    unsigned e=pp51[part][P_ENGINE];
    if(pp51[part][P_IFXON]&&(((cfg63[part][0]&28)&&(e==E_TEK||e==E_KICK||pp51[part][P_IFX]>=7))||(pp51[part][P_IFX]>=8&&(e==E_TEK||e==E_KICK))))return 3;
    return 1+((cfg63[part][0]&60)!=0 || e==E_KICK || e==E_TEK || e==E_DRONE || ((e==E_BASS||e==E_ACID)&&pp51[part][P_IFXON]&&pp51[part][P_IFX]) || (pp51[part][P_IFX]>=7&&pp51[part][P_IFXON]));
}
// Only admit new layers when they fit the 16 render ticks.
// Recompute from active slots because completed tails leave stale jobs.
static unsigned load92(void){
    unsigned i,sum=0;
    for(i=0;i<16;i++)if(v51_active&(1u<<i))sum+=cost63(owner63[i]);
    return sum;
}
static void schedule63(unsigned protect){
    unsigned i,n=0,load=0;
    for(i=0;i<16;i++)if(v51_active&(1u<<i)){
        work63[i]=cost63(owner63[i]);load+=work63[i];n++;
    }
    // No victim selection. Changes are checked before admission.
    if(load>16)return;
    jobs63=0;
    for(i=0;i<16;i++)if(v51_active&(1u<<i)){
        plan63[jobs63++]=i|(work63[i]==2?16:work63[i]==3?64:0);
        if(work63[i]==2)plan63[jobs63++]=i|48;
        if(work63[i]==3){plan63[jobs63++]=i|80;plan63[jobs63++]=i|96;}
    }
    dirty63=1;
}
static void kill63(unsigned part) {
    unsigned i;
    for(i=0;i<16;i++)if(owner63[i]==part){
        v51_active &= ~(1u<<i);
        v51[i].env=v51[i].attacking=0;v51[i].low[0]=v51[i].low[1]=v51[i].band[0]=v51[i].band[1]=0;
    }
}
static void config63(unsigned v){
    unsigned part=(v>>12)&15,k=(v>>8)&15,x=v&255;
    if(k>3)return;
    if(!k && ((cfg63[part][0]^x)&60))kill63(part);
    cfg63[part][k]=x;
}
static unsigned poly63(unsigned part){
    unsigned e=pp51[part][P_ENGINE];
    return e==E_BASS||e==E_LEAD||e==E_PLUCK||e==E_HOOVER||e==E_STAB ? 1+(cfg63[part][0]&3):1;
}
static unsigned trim65[16];
typedef struct {unsigned lo,hi,again,flags;} Window65;
static Window65 windows65[16];
static void region65(Voice51 *s,unsigned part,unsigned note,unsigned choice){
    unsigned t=trim65[part],a=(t&63)*64,b=4096-((t>>6)&63)*64;
    unsigned chop=(t>>18)&3,offset=((t>>12)&63)*64;
    unsigned pcm=choice&&choice<=4?choice-1:(part+(t>>22))&3;
    Window65 *w=windows65+s->slot;
    if(b<=a)b=a+64;
    if(chop){
        unsigned count=chop==1?8:16,len=(b-a)/count;
        a+=(note&(count-1))*len;b=a+len;
        s->inc=v51_note_inc(part,60);
    }else if(!(t&4095))a=pp51[part][P_SHAPE]*16;
    {
        unsigned end=length72[pcm];
        if(end && end<4096){
            a=(a*end)>>12;b=(b*end)>>12;offset=(offset*end)>>12;
            if(b<=a)b=a+1;
        }
    }
    if(chop==3){
        unsigned total=length72[pcm]?length72[pcm]:4096;
        unsigned span=64-(t&63)-((t>>6)&63);
        unsigned width=span&&span<=64?(span*total)>>10:0;
        if((note&15)!=0)a=snap73(pcm,a,width,total);
        if((note&15)!=15)b=snap73(pcm,b,width,total);
    }
    if(speed71[pcm]&4){a*=2;b*=2;offset*=2;}
    if(offset>=b-a)offset=0;
    w->lo=a<<16;w->hi=b<<16;w->flags=pcm|((t>>18)&12);
    s->pos=(w->flags&4)?(b-1)<<16:w->lo;
    w->again=(w->flags&4)?(b-1-offset)<<16:(a+offset)<<16;
}
// Keep pending FX settings paired and retry on this part's next attack.
static void fx92(unsigned p){
    unsigned before94=cost63(p),i,fx=pp51[p][P_IFX],on=pp51[p][P_IFXON];
    pp51[p][P_IFX]=want92[p][0];pp51[p][P_IFXON]=want92[p][1];
    if(load92()>budget94 && cost63(p)>before94){
        pp51[p][P_IFX]=fx;pp51[p][P_IFXON]=on;
        return;
    }
    pending92&=~(1u<<p);
    if(fx!=pp51[p][P_IFX])for(i=0;i<16;i++)
        if(owner63[i]==p&&(v51_active&(1u<<i)))alloc64(&v51[i],pp51[p][P_IFX]);
    schedule63(16);
}
__attribute__((noinline)) static void v51_hit(unsigned v) {
    unsigned part=v&15,note=(v>>4)&127,vel=(v>>11)&127,gate=(v>>18)&31;
    unsigned e=pp51[part][P_ENGINE], bpm=param[DT_BPM]<40?120:(unsigned)param[DT_BPM];
    unsigned i,slot=16,free_slot=16,old=16,quiet=16,n=0,mine=0,used95=0,limit=poly63(part);
    int32_t low=0x7fffffff;
    Voice51 *s;
    for(i=0;i<16;i++){
        Voice51 *q=&v51[i];
        if(!(v51_active&(1u<<i))){if(free_slot==16||i==part)free_slot=i;continue;}
        n++;used95+=work63[i];
        // Quietest voice; on a tie the older one, so a fresh hit is not taken first.
        if(q->fast || q->env<low || (q->env==low && clock63-age63[i]>clock63-age63[quiet])){low=q->fast?-1:q->env;quiet=i;}
        if(owner63[i]!=part)continue;
        if(!vel){if(q->note==note && q->adsr && q->key){q->hold=0;q->attacking=0;q->key=0;}continue;}
        mine++;
        if(old==16||clock63-age63[i]>clock63-age63[old])old=i;
        if(limit==1||q->note==note)slot=i;
    }
    if(!vel)return;
    if(pending92&(1u<<part)){fx92(part);used95=load92();}
    if(slot==16){
        // New layers must fit the budget. A steal reuses a voice and may not raise the load past it.
        if(mine>=limit)slot=old;
        else if(n<cap51 && free_slot<16 && used95+cost63(part)<=budget94)slot=free_slot;
        else if(quiet<16 && (cost63(part)<=work63[quiet] || used95-work63[quiet]+cost63(part)<=budget94))slot=quiet;
    }
    if(slot>=16)return;
    s=&v51[slot];
    if(owner63[slot]!=part || limit>1){
        Voice51 clean={0};*s=clean;
        v51_active&=~(1u<<slot);
    }
    owner63[slot]=part;age63[slot]=++clock63;
    { static const uint8_t k93[5]={P_LEVEL,P_TONE,P_RES,P_SEND,P_MIX}; unsigned i; for(i=0;i<5;i++)s->sm[i]=pp51[part][k93[i]]; }   // 93: snap at the note
    s->slot=slot;s->note=note;s->adsr=(cfg63[part][0]>>5)&1;s->key=(v>>23)&1;
    alloc64(s,pp51[part][P_IFX]);s->fxcount=0;
    s->vel = vel;
    s->inc = v51_note_inc(part, note);
    s->penv = 32767;
    s->count = 0;
    s->lfo_inc = 28u * (uint32_t)(pp51[part][P_RATE] + 1) * (uint32_t)(pp51[part][P_RATE] + 1);
    s->fast = 0;
    s->hold = (e == E_BASS || e == E_LEAD || e == E_ACID || e == E_HOOVER) ? gate * (30000u / bpm) : 0;
    if(s->adsr){s->env=0;s->hold=s->key?0xffffffffu:(gate?gate:1)*(30000u/bpm);}
    s->accent = vel >= 110;
    // Glide: a sounding Acid voice slides from where it is, otherwise it starts on the note.
    if (!(e == E_ACID && pp51[part][P_RATE] && (v51_active & (1u << slot)))) s->cur = s->inc;
    if (e == E_STAB) {
        static const uint8_t chord[4][2] = {{3, 7}, {4, 7}, {5, 7}, {7, 12}};  // minor, major, sus4, power
        const uint8_t *c = chord[pp51[part][P_SHAPE] >> 6];
        s->inc2 = v51_note_inc(part, note + c[0]);
        s->inc3 = v51_note_inc(part, note + c[1]);
    }
    if (e == E_HAT) {   // choke: a new hat cuts the other hat parts (closed hat chokes open hat)
        unsigned j;
        for (j = 0; j < 16; j++) if (j != slot && pp51[owner63[j]][P_ENGINE] == E_HAT) v51[j].fast = 1;
    }
    if (e == E_KICK || e == E_TEK) { s->ph = 0; s->f1 = s->f2 = 0; s->f3 = 32767; sc_hold51 = 60; }   // 61r2: slow pitch env, duck
    if (e == E_SAMPLE) {
        // Q16 playback rate relative to note 60. Division only at trigger time.
        region65(s,part,note,(v>>24)&7);
        s->rate = (s->inc / (NOTE_INC(60u) >> 14)) >> (speed71[windows65[s->slot].flags&3]&3);   // 61: slots hold 12 kHz audio, so note 60 = 0.25 per 48 kHz sample
        
    }
    if (pp51[part][P_ATTACK] >= 4) s->attacking = 1;   // 61: 1-3 used to pick attack step 0 and stay silent
    else { s->env = 1 << 30; s->attacking = 0; }
    v51_active |= 1u << slot;
    schedule63(slot);
}

__attribute__((noinline)) static void v51_param(unsigned v) {
    unsigned i, part = (v >> 12) & 15, k = (v >> 8) & 15, value = v & 255;
    if (k >= P_COUNT) return;
    if (k == P_ENGINE) {
        unsigned j;
        if (value >= E_COUNT) return;
        pending92&=~(1u<<part);
        // A new engine starts from its own defaults but keeps level and pan.
        for (j = P_PITCH; j < P_COUNT; j++) pp51[part][j] = engine_defaults[value][j];
        kill63(part);
    }
    if (k == P_IFX && value > 23) return;
    if(k==P_IFX||k==P_IFXON){
        if(!(pending92&(1u<<part))){
            want92[part][0]=pp51[part][P_IFX];
            want92[part][1]=pp51[part][P_IFXON];
        }
        want92[part][k==P_IFXON]=value;
        pending92|=1u<<part;
        fx92(part);
        return;
    }
    pp51[part][k] = value;
    if (k == P_RATE || k == P_ENGINE)   // keep a sounding note's LFO in step with the knob
        for(i=0;i<16;i++)if(owner63[i]==part)v51[i].lfo_inc = 28u * (uint32_t)(pp51[part][P_RATE] + 1) * (uint32_t)(pp51[part][P_RATE] + 1);
}

__attribute__((noinline)) static void v51_all_off(void) {
    unsigned i;
    for (i = 0; i < 16; i++) { v51[i].fast = 1; v51[i].hold = 0; v51[i].attacking = 0; }
}

static inline int32_t v51_lp(int32_t *st, int32_t x, int32_t c) {
    *st += ((x - *st) * c) >> 8;
    return *st;
}

// Chamberlin state-variable low-pass. c 0..255 cutoff, res 0..255. States clamped so
// every product stays inside 32 bits. Max f 24000/32768 keeps it stable at 48 kHz.
static int32_t v51_svf(Voice51 *s, int32_t x, int32_t c, unsigned res) {
    int32_t f = s->fq, q = 32000 - (int32_t)res * 118, hp;
    if ((s->count & 7) == 1) {   // count is 1 on the first sample after a hit
        if (c < 2) c = 2;
        if (c > 255) c = 255;
        f = (c * c * 3) >> 3;
        if (f > 24000) f = 24000;
        s->fq = f;
    }
    s->f1 += (f * s->f2) >> 15;
    if (s->f1 > 65535) s->f1 = 65535; else if (s->f1 < -65535) s->f1 = -65535;
    hp = x - s->f1 - ((q * s->f2) >> 14);
    if (hp > 65535) hp = 65535; else if (hp < -65535) hp = -65535;
    s->f2 += (f * hp) >> 15;
    if (s->f2 > 65535) s->f2 = 65535; else if (s->f2 < -65535) s->f2 = -65535;
    return s->f1;
}

// Cheap soft clip: x - x^3/4 above half scale.
static int32_t v51_soft(int32_t y) {
    y = clamp16(y);
    return y - (((((y * y) >> 15) * y) >> 15) >> 2);
}

// 54: one sample of one voice. Always inlined with a constant engine, so each
// engine gets its own tight loop with the parameters held in locals.
// ADSR follows gate duration even when it ends before attack completes.
__attribute__((noinline)) static void env63(Voice51 *s,const int32_t *p,unsigned part,int *dead){
    if(s->hold){
        if(!s->key)s->hold--;
        if(s->attacking){
            unsigned step=p[P_ATTACK]>=4?attack_k[p[P_ATTACK]>>2]:1u<<30;
            if(step>=(1u<<30)-(unsigned)s->env){s->env=1<<30;s->attacking=0;}
            else s->env+=(int32_t)step;
        }else{
            int32_t target=(int32_t)cfg63[part][1]<<22;
            int32_t diff=s->env-target;
            if(diff>=32768)s->env-=(int32_t)(((unsigned)(diff>>15)*decay_k[p[P_DECAY]>>2])>>9)+1;
            else s->env=target;
        }
    }else{
        s->attacking=0;
        s->env-=(int32_t)(((unsigned)(s->env>>15)*decay_k[cfg63[part][2]>>2])>>9)+1;
        if(s->env<32768){s->env=0;*dead=1;}
    }
}
__attribute__((noinline)) static int32_t filter63(Voice51 *s,int32_t x,int mode,int f,int q){
    int i;
    for(i=0;i<(mode>3?2:1);i++){
        int32_t lo=clamp16(s->low[i]+((f*s->band[i])>>15));
        int32_t hi=clamp16(x-lo-((q*s->band[i])>>14));
        int32_t bp=clamp16(s->band[i]+((f*hi)>>15));
        s->low[i]=lo;s->band[i]=bp;
        x=mode==1||mode==4?lo:mode==2||mode==5?hi:bp;
    }
    return x;
}
static inline __attribute__((always_inline)) int32_t v51_sample(Voice51 *s, const int32_t *p,
        const unsigned e, unsigned part, uint32_t *noise, int *dead) {
    int32_t e15, y = 0, n, c;

    // Envelope: linear attack, optional hold, exponential decay.
    if(s->adsr&&!s->fast){env63(s,p,part,dead);if(*dead)return 0;}
    else if (s->attacking) {
        s->env += p[P_ATTACK] >= 4 ? (int32_t)attack_k[p[P_ATTACK] >> 2] : (1 << 30);   // 61: knob turned to 0-3 mid-attack
        if (s->env >= (1 << 30)) { s->env = 1 << 30; s->attacking = 0; }
    } else if (s->hold) {
        s->hold--;
    } else {
        uint32_t k = s->fast ? decay_k[0] : decay_k[p[P_DECAY] >> 2];
        if (e == E_CLAP && s->count < 1440 && !s->fast) k = 0;
        if ((e == E_KICK || e == E_TEK) && s->count < 360 && !s->fast) k = 0;   // 61r2: 7.5 ms full-level punch
        if (e == E_DRONE && !s->fast) k = (k >> 3) + 1;   // 61: drones ring 8x longer
        s->env -= (int32_t)(((uint32_t)(s->env >> 15) * k) >> 9) + 1;
        if (s->env < 32768) { s->env = 0; *dead = 1; return 0; }
    }
    e15 = s->env >> 15;
    s->count++;
    // 54: noise and LFO are only advanced by the engines that read them.
    if (e <= E_CLAP || e == E_TEK) {
        *noise = *noise * 1664525u + 1013904223u;
        n = (int32_t)(*noise >> 16) - 32768;
    } else n = 0;
    if (e == E_BASS || e == E_LEAD || e == E_DRONE) s->lfo += s->lfo_inc;

    switch (e) {
    case E_KICK: case E_TEK: {
        // 61r2 analog kick: fast exponential pitch drop (RATE = speed, SHAPE = depth), a slow
        // body drop, a 2 ms click (DEPTH), warm drive (RES) and a low-pass (TONE).
        // TEK: deeper sweep, harder drive, low rumble after the hit.
        int32_t drive = e == E_TEK ? 64 + p[P_RES] : p[P_RES] >> 1;
        uint32_t base = s->inc;
        uint32_t inc = base + (base >> 8) * (uint32_t)((p[P_SHAPE] * s->penv) >> (e == E_TEK ? 11 : 12))
                     + (((base >> 8) * (uint32_t)(s->f3 >> 7)) >> 2);
        s->penv -= (s->penv >> (6 + (p[P_RATE] >> 6))) + 1; if (s->penv < 0) s->penv = 0;
        s->f3 -= (s->f3 >> 12) + 1; if (s->f3 < 0) s->f3 = 0;
        s->ph += inc;
        y = sine_q15(s->ph);
        if (s->count < 96) y += (((n >> 1) * (96 - (int32_t)s->count) * 683) >> 16) * p[P_DEPTH] >> 8;
        y = v51_curve((y * (32 + drive)) >> 5);
        if (e == E_TEK) { v51_lp(&s->f2, n, 6); y = clamp16(y + ((s->f2 * p[P_DEPTH]) >> 7)); }
        if (p[P_TONE] < 255) y = v51_lp(&s->f1, y, p[P_TONE] + 1);
        break;
    }
    case E_SNARE: {
        int32_t body, sh = p[P_SHAPE];
        s->penv -= (s->penv >> 9) + 1; if (s->penv < 0) s->penv = 0;
        s->ph += s->inc + (s->inc >> 16) * (uint32_t)(s->penv >> 1);
        body = (sine_q15(s->ph) * e15) >> 15;
        c = 16 + (p[P_TONE] >> 1);
        v51_lp(&s->f1, n, c);
        y = ((body * (256 - sh)) >> 8) + (((n - (s->f1 >> 1)) * sh) >> 9);
        break;
    }
    case E_HAT: {
        int32_t metal;
        s->ph += s->inc;
        s->ph2 += s->inc + ((s->inc >> 6) * 29);
        s->ph3 += s->inc + ((s->inc >> 7) * 79);
        metal = ((int32_t)s->ph >> 31 | 1) * 8192 + ((int32_t)s->ph2 >> 31 | 1) * 8192
              + ((int32_t)s->ph3 >> 31 | 1) * 8192;
        y = metal + (((n - metal) * p[P_SHAPE]) >> 8);
        v51_lp(&s->f1, y, 8 + (p[P_TONE] >> 1));
        y = clamp16(y - s->f1);
        break;
    }
    case E_CLAP: {
        int32_t f = 1200 + p[P_TONE] * 10, hp, burst;
        s->f1 = clamp16(s->f1 + ((f * s->f2) >> 14));          // low-pass
        hp = clamp16(n - s->f1 - ((s->f2 * 6000) >> 14));
        s->f2 = clamp16(s->f2 + ((f * hp) >> 14));             // band-pass
        y = s->f2 * 2;
        if (s->count < 1440) {
            unsigned m = s->count;   // count % 480 without a divide
            m -= m >= 960 ? 960 : m >= 480 ? 480 : 0;
            burst = 32767 - (int32_t)m * 60;
            y = (y * burst) >> 15;
        }
        y = clamp16(y);
        break;
    }
    case E_BASS: {
        int32_t mod, idx = (p[P_SHAPE] * (e15 + 8192)) >> 8;
        s->ph2 += s->inc * (1u + (p[P_SHAPE] >> 7));
        mod = sine_q15(s->ph2);
        s->ph += s->inc;
        y = sine_q15(s->ph + ((uint32_t)(mod * idx) << 1));
        c = p[P_TONE] + ((sine_q15(s->lfo) * p[P_DEPTH]) >> 16) + (e15 >> 9);
        if (c < 4) c = 4;
        if (c > 255) c = 255;
        y = v51_svf(s, y, c, p[P_RES]);
        break;
    }
    case E_LEAD: {
        int32_t a, b;
        s->ph += s->inc;
        // Lead PWM stores its threshold above the normal shape byte in the block copy.
        unsigned shape=(unsigned)p[P_SHAPE];
        s->ph2 += s->inc + (s->inc >> 14) * (shape&255);
        a = (int32_t)s->ph >> 16;
        b = (int32_t)s->ph2 >> 16;
        if(shape>255){
            int width=(int)(shape>>8);
            b=((int)(s->ph2>>24)<width?32768:0)-width*128;
        }
        y = (a + b) >> 1;
        c = (p[P_TONE] >> 1) + (e15 >> 8) + ((sine_q15(s->lfo) * p[P_DEPTH]) >> 16);
        if (c < 4) c = 4;
        if (c > 255) c = 255;
        y = v51_svf(s, y, c, p[P_RES]);
        break;
    }
    case E_ACID: {
        int32_t saw, sq, amt = p[P_DEPTH];
        int32_t d = (int32_t)(s->inc - s->cur);
        s->cur += p[P_RATE] ? (uint32_t)(d >> (4 + (p[P_RATE] >> 5))) : (uint32_t)d;
        s->ph += s->cur;
        saw = (int32_t)s->ph >> 16;
        sq = (int32_t)s->ph < 0 ? -26000 : 26000;
        y = saw + (((sq - saw) * p[P_SHAPE]) >> 8);
        s->penv -= (s->penv >> (11 + (p[P_DECAY] >> 6))) + 1; if (s->penv < 0) s->penv = 0;
        if (s->accent) amt += amt >> 1;
        c = p[P_TONE] + ((amt * s->penv) >> 15);
        y = v51_soft(v51_svf(s, y, c, p[P_RES]) + (s->accent ? y >> 3 : 0));
        if (s->accent) y += y >> 2;
        break;
    }
    case E_STAB: {
        uint32_t det = (uint32_t)p[P_RATE];
        s->ph += s->inc;
        s->ph2 += s->inc2 + (s->inc2 >> 14) * det;
        s->ph3 += s->inc3 - (s->inc3 >> 14) * det;
        y = ((((int32_t)s->ph >> 16) + ((int32_t)s->ph2 >> 16) + ((int32_t)s->ph3 >> 16)) * 21845) >> 16;  // /3
        c = (p[P_TONE] >> 1) + ((p[P_DEPTH] * e15) >> 16) + 16;
        y = v51_svf(s, y, c, p[P_RES]);
        break;
    }
    case E_DRONE: {   // 61: three detuned saws + sub sine, low-pass slowly swept by its own LFO
        uint32_t det = (uint32_t)p[P_SHAPE] + 1;
        s->ph += s->inc;
        s->ph2 += s->inc + (s->inc >> 15) * det;
        s->ph3 += s->inc - (s->inc >> 15) * det;
        s->pos += s->inc >> 1;
        y = ((((int32_t)s->ph >> 16) + ((int32_t)s->ph2 >> 16) + ((int32_t)s->ph3 >> 16)) * 21845) >> 16;
        y = (y * 3 + sine_q15(s->pos)) >> 2;
        c = p[P_TONE] + ((sine_q15(s->lfo) * p[P_DEPTH]) >> 16);
        if (c < 4) c = 4;
        if (c > 255) c = 255;
        y = v51_svf(s, y, c, p[P_RES]);
        break;
    }
    case E_HOOVER: {  // 61: detuned saws an octave apart with a pitch scoop into the note
        uint32_t det = (uint32_t)p[P_SHAPE] + 1, sc = (uint32_t)((p[P_DEPTH] * s->penv) >> 15);
        uint32_t inc = s->inc - (s->inc >> 9) * sc;
        s->penv -= (s->penv >> (9 + (p[P_RATE] >> 6))) + 1; if (s->penv < 0) s->penv = 0;
        s->ph += inc;
        s->ph2 += inc + (inc >> 14) * det;
        s->ph3 += (inc >> 1) - (inc >> 15) * det;
        y = ((((int32_t)s->ph >> 16) + ((int32_t)s->ph2 >> 16) + ((int32_t)s->ph3 >> 16)) * 21845) >> 16;
        c = p[P_TONE] + (e15 >> 9);
        if (c > 255) c = 255;
        y = v51_soft(v51_svf(s, y, c, p[P_RES]));
        break;
    }
    case E_PLUCK: {
        int32_t mod, idx = (((e15 * e15) >> 15) * p[P_TONE]) >> 7;
        s->ph += s->inc;
        s->ph2 += (s->inc >> 1) * (2u + (p[P_SHAPE] >> 5));
        mod = sine_q15(s->ph2);
        y = sine_q15(s->ph + ((uint32_t)(mod * idx) << 1));
        break;
    }
    default: { // E_SAMPLE: 8-bit slot part&3, sine blip when the slot is empty
        Window65 *w=windows65+s->slot;
        unsigned slot=w->flags&3,i;
        if((s->pos<w->lo||s->pos>=w->hi)&&(w->flags&8))s->pos=w->again;
        i=s->pos>>16;
        if ((loaded & (1u << slot)) && s->pos>=w->lo && s->pos<w->hi) {
            unsigned j=i+1<(w->hi>>16)?i+1:i;
            int32_t a,b;
            if(speed71[slot]&4){a=read95(slot,i);b=read95(slot,j);}
            else {if(i>=4096){*dead=1;return 0;}a=pool.pcm[slot][i];b=pool.pcm[slot][j&4095];}
            y = a * 256 + (((b - a) * (int32_t)(s->pos & 65535)) >> 8);
            s->pos += (w->flags&4)?0u-s->rate:s->rate;
        } else if (loaded & (1u << slot)) {
            s->env = 0; *dead = 1; return 0;
        } else {
            s->ph += s->inc;
            y = sine_q15(s->ph) >> 1;
        }
        if (p[P_TONE] < 255) y = v51_lp(&s->f1, y, p[P_TONE] + 1);
        break;
    }
    }
    y = (((y * e15) >> 15) * (int32_t)s->vel) >> 7;
    if (p[P_IFXON] && p[P_IFX]) y = p[P_IFX]>=8?insert64(s,clamp16(y),p[P_IFX],p[P_MIX]):fx51(((unsigned)p[P_IFX] << 8) | p[P_MIX], &s->ifx, y);
    y = (y * (p[P_LEVEL] + 1)) >> 8;
    return y;
}

// 54: render V51_BLOCK samples of one voice and add them, panned, into the
// left / right / send accumulators. Same arithmetic per sample as build 53.
#define V51_BLOCK 16
static inline __attribute__((always_inline)) void v51_run(Voice51 *s, const int32_t *p,
        const unsigned e, unsigned part, uint32_t *noise, int32_t (*acc)[V51_BLOCK]) {
    int32_t gr = p[P_PAN] == 255 ? 256 : p[P_PAN], gl = 256 - gr, gs = p[P_SEND];
    int32_t md = -(int32_t)((fxd51 >> part) & 1), mr = -(int32_t)((fxr51 >> part) & 1);
    int32_t *pl = acc[(fxm51 >> part) & 1 ? 0 : 4], *pr = pl + V51_BLOCK, *ps = acc[2], *pm = acc[3];
    unsigned k;
    int dead = 0;
    int mode=(cfg63[part][0]>>2)&7;
    int c=p[P_TONE]+(((int)cfg63[part][3]-128)*(s->env>>15)>>15);
    c=c<8?8:c>245?245:c;
    int f=(c*c*3)>>3, q=26000-p[P_RES]*92;
    for (k = offset63; k < span63; k++) {
        int32_t y = v51_sample(s, p, e, part, noise, &dead);
        if (dead) { v51_active &= ~(1u << s->slot); break; }
        if(mode)y=filter63(s,y,mode,f,q);
        int32_t ys = (y * gs) >> 8;
        pl[k] += (y * gl) >> 7;      // drive slot off: l/r go to the clean pair 4/5
        pr[k] += (y * gr) >> 7;
        ps[k] += ys & md;            // delay / room slot bits as all-ones or zero masks
        pm[k] += ys & mr;
    }
}

__attribute__((noinline)) static void v51_block(unsigned slot, int32_t (*acc)[V51_BLOCK]) {
    unsigned part=owner63[slot];
    Voice51 s = v51[slot];          // local copy: no aliasing with the accumulators
    int32_t p[P_COUNT];
    uint32_t noise = noise51;
    unsigned k;
    for (k = 0; k < P_COUNT; k++) p[k] = pp51[part][k];
    {   // 93: knob moves glide (about 15 ms for the full range) instead of jumping
        static const uint8_t k93[5]={P_LEVEL,P_TONE,P_RES,P_SEND,P_MIX};
        for (k = 0; k < 5; k++) {
            int32_t c = s.sm[k], d = p[k93[k]] - c;
            if (d) { c += d > 0 ? (d >> 3) + 1 : -((-d) >> 3) - 1; s.sm[k] = (uint8_t)c; p[k93[k]] = c; }
        }
    }
    uint32_t inc0 = s.inc, inc2 = s.inc2, inc3 = s.inc3, rate0 = s.rate;
    const uint8_t *L = lfo51[part];
    if (L[0] && L[0] < L_COUNT && L[2]) {
        int32_t m=mod63[part];
        if(!(modmask63&(1u<<part))){
        uint32_t r = (uint32_t)L[1] + 8u, ph = lfo_ph51[part], nph = ph + 448u * r * r;   // 16 samples of 28*(r)^2
        int32_t w;
        // 3000 blocks/second. Four speed bands from two beats to a sixteenth.
        if(L[3]==7){
            unsigned bpm=param[DT_BPM]<40?120u:(unsigned)param[DT_BPM];
            nph=ph+((11930u*bpm)<<(L[1]>>6));
        }
        lfo_ph51[part] = nph;
        switch (L[3]) {
        case 1: w = (int32_t)(ph >> 15) - 65536; w = (w < 0 ? -w : w) - 32768; break;      // triangle
        case 2: w = ph & 0x80000000u ? -32767 : 32767; break;                              // square
        case 3: w = 32767 - (int32_t)(ph >> 16); break;                                    // saw down
        case 4: if (nph < ph) { lfo_rnd51 = lfo_rnd51 * 1664525u + 1013904223u; lfo_sh51[part] = (int32_t)(lfo_rnd51 >> 16) - 32768; }
                w = lfo_sh51[part]; break;                                                 // random (S&H)
        case 5: w=(int32_t)(ph>>16)-32768;break;
        case 6: w=(int32_t)(ph>>29)*8192-28672;break;
        default: w = sine_q15(ph); break;                                                  // sine
        }
        m = mod63[part] = (w * (int32_t)L[2]) >> 15;modmask63|=1u<<part;}                                             // -255..255
        if (L[0] == L_PITCH) {           // up to about +-1 octave
            s.inc += (uint32_t)(((int32_t)(s.inc >> 9)) * m); s.inc2 += (uint32_t)(((int32_t)(s.inc2 >> 9)) * m);
            s.inc3 += (uint32_t)(((int32_t)(s.inc3 >> 9)) * m); s.rate += (uint32_t)(((int32_t)(s.rate >> 9)) * m);
        } else if(L[0]==L_PWM){
            if(p[P_ENGINE]==E_LEAD)p[P_SHAPE]|=(128+((m*112)>>8))<<8;
        } else {
            k = lfo_param51[L[0]];
            m += p[k] == 255 && k == P_PAN ? 256 : p[k];
            p[k] = m < 0 ? 0 : m > 255 ? 255 : m;
        }
    }
    {   // 59: A/B crossfader as a level scale, once per block (exact at the centre; 0 = silent)
        int32_t xg = part < 8 ? (xf51 <= 128 ? 256 : (255 - xf51) * 2) : (xf51 >= 128 ? 256 : xf51 * 2);
        p[P_LEVEL] = (((p[P_LEVEL] + 1) * xg) >> 8) - 1;
    }
    if (sc51 && p[P_ENGINE] != E_KICK && p[P_ENGINE] != E_TEK) {   // 61r2: kick duck
        int32_t g = 256 - (sc51 >> 8);
        p[P_LEVEL] = (((p[P_LEVEL] + 1) * g) >> 8) - 1; p[P_SEND] = (p[P_SEND] * g) >> 8;
    }
    v51_run(&s,p,p[P_ENGINE],part,&noise,acc);
    s.inc = inc0; s.inc2 = inc2; s.inc3 = inc3; s.rate = rate0;
    v51[slot] = s;
    noise51 = noise;
}

// 54: staggered block rendering. At sample slot k of a block, voice k renders its
// next 16 samples into the "next" accumulators, so the work per sample is one
// voice block whatever the number of sounding parts. Output is 16 samples
// (0.33 ms) behind the trigger; a hit or knob change lands within 0.33-0.67 ms.
static int32_t acc51[2][6][V51_BLOCK];
static unsigned slot51, cur51;
static void v51_clear(void) {
    unsigned i, j, k;
    for (i = 0; i < 2; i++) for (j = 0; j < 6; j++) for (k = 0; k < V51_BLOCK; k++) acc51[i][j][k] = 0;
    slot51 = cur51 = 0; sc51 = sc_hold51 = 0;
}
static void v51_mix(void) {
    int32_t l, r, snd, rm, cl, cr;
    int32_t (*now)[V51_BLOCK] = acc51[cur51], (*next)[V51_BLOCK] = acc51[cur51 ^ 1];
    unsigned k = slot51;
    if(!k){
        modmask63=0;
        if(dirty63){unsigned i;live63=jobs63;for(i=0;i<live63;i++)run63[i]=plan63[i];dirty63=0;}
    }
    if(k<live63){
        unsigned job=run63[k],slot=job&15;
        if((v51_active&(1u<<slot))&&work63[slot]==((job&64)?3:1+((job>>4)&1))){
            offset63=job&32?8:0;span63=(job&48)==16?8:16;
            if(job&64){offset63=job&32?11:job&16?6:0;span63=job&32?16:job&16?11:6;}
            v51_block(slot,next);
        }
    }
    l = now[0][k]; r = now[1][k]; snd = now[2][k]; rm = now[3][k]; cl = now[4][k]; cr = now[5][k];
    now[0][k] = now[1][k] = now[2][k] = now[3][k] = now[4][k] = now[5][k] = 0;
    if (++slot51 == V51_BLOCK) {
        slot51 = 0; cur51 ^= 1;
        if (sc_hold51) { sc_hold51--; sc51 += ((duck51 << 8) - sc51) >> 2; }   // 61r2: duck attack/hold
        else sc51 -= (sc51 >> 7) + (sc51 > 0);                                 // release
    }
    vsend51 = snd >> 1;
    vroom51 = rm >> 1;
    vclean51 = ((cl >> 1) + (cr >> 1)) >> 1;
    vmid51 = ((l >> 1) + (r >> 1)) >> 1;
    l += cl; r += cr;
    l >>= 1; r >>= 1;
    vside51 = (r - l) >> 1;
}

// Peak limiter on the final stereo pair. Instant attack, ~85 ms release.
static void v51_limit(int32_t *left, int32_t *right) {
    int32_t l = *left, r = *right;
    unsigned a = (unsigned)(l < 0 ? -l : l), b = (unsigned)(r < 0 ? -r : r);
    if (b > a) a = b;
    if (a > 32767) clips51++;
    if (lim51) {
        unsigned recalc = 0;
        if (a > lim_env51) { lim_env51 = a; recalc = a > 29000; }
        else lim_env51 -= (lim_env51 >> 12) + (lim_env51 ? 1 : 0);
        if (recalc || !(++lim_tick51 & 15))
            lim_gain51 = lim_env51 > 29000 ? (29000u << 15) / lim_env51 : 32768;
        l = (l * (int32_t)lim_gain51) >> 15;
        r = (r * (int32_t)lim_gain51) >> 15;
    }
    l = clamp16(l); r = clamp16(r);
    a = (unsigned)(l < 0 ? -l : l); b = (unsigned)(r < 0 ? -r : r);
    if (a > peak51) peak51 = a;
    if (b > peak51) peak51 = b;
    *left = l; *right = r;
}
