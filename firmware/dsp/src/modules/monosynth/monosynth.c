/*----------------------------------------------------------------------

                     This file is part of Freetribe

                https://github.com/bangcorrupt/freetribe

                                License

                   GNU AFFERO GENERAL PUBLIC LICENSE
                      Version 3, 19 November 2007

                           AGPL-3.0-or-later

 Freetribe is free software: you can redistribute it and/or modify it
under the terms of the GNU Affero General Public License as published by
   the Free Software Foundation, either version 3 of the License, or
                  (at your option) any later version.

     Freetribe is distributed in the hope that it will be useful,
      but WITHOUT ANY WARRANTY; without even the implied warranty
        of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
          See the GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
 along with this program. If not, see <https://www.gnu.org/licenses/>.

                       Copyright bangcorrupt 2023

----------------------------------------------------------------------*/

/**
 * @file    monosynth.c
 *
 * @brief   A monophonic synth module for Freetribe.
 */

/*----- Includes -----------------------------------------------------*/

#include <stdint.h>

#include "module.h"
#include "types.h"
#include "utils.h"

typedef enum {
    PARAM_AMP,
    PARAM_FREQ,
    PARAM_OSC_PHASE,
    PARAM_LFO_PHASE,
    PARAM_GATE,
    PARAM_VEL,
    PARAM_AMP_LEVEL,
    PARAM_AMP_ENV_ATTACK,
    PARAM_AMP_ENV_DECAY,
    PARAM_AMP_ENV_SUSTAIN,
    PARAM_AMP_ENV_RELEASE,
    PARAM_AMP_ENV_DEPTH,
    PARAM_FILTER_ENV_DEPTH,
    PARAM_FILTER_ENV_ATTACK,
    PARAM_FILTER_ENV_DECAY,
    PARAM_FILTER_ENV_SUSTAIN,
    PARAM_FILTER_ENV_RELEASE,
    PARAM_PITCH_ENV_DEPTH,
    PARAM_PITCH_ENV_ATTACK,
    PARAM_PITCH_ENV_DECAY,
    PARAM_PITCH_ENV_SUSTAIN,
    PARAM_PITCH_ENV_RELEASE,
    PARAM_CUTOFF,
    PARAM_RES,
    PARAM_TUNE,
    PARAM_OSC_TYPE,
    PARAM_FILTER_TYPE,
    PARAM_AMP_LFO_DEPTH,
    PARAM_AMP_LFO_SPEED,
    PARAM_FILTER_LFO_DEPTH,
    PARAM_FILTER_LFO_SPEED,
    PARAM_PITCH_LFO_DEPTH,
    PARAM_PITCH_LFO_SPEED,
    PARAM_OSC_BASE_FREQ,
    PARAM_FILTER_BASE_CUTOFF,
    PARAM_PHASE_RESET,
    PARAM_RETRIGGER,

    DT_RUN, DT_BPM, DT_MASK, DT_LEN = DT_MASK + 16,
    DT_WAVE = DT_LEN + 4, DT_RATE, DT_DEPTH, DT_RING, DT_REPEAT, DT_FX,
    DT_GAIN=DT_FX+14, DT_PAN=DT_GAIN+2, DT_VOICE=DT_PAN+2, DT_OP=DT_VOICE+32, DT_EXTRA=DT_OP+8, DT_BUS=DT_EXTRA+16, DT_DEST=DT_BUS+8, DT_INPUT=DT_DEST+4,
    DT_SAVE,DT_LAUNCH,DT_APPEND,DT_CLEAR,DT_LIVE,DT_TOGGLE,
    DT_SCOPE,DT_ERASE,DT_RECORD,DT_MIX,DT_TYPE,PARAM_COUNT
} e_param;

// Digitribe 0.1. Unsigned phase wraps once per cycle. Quarter-wave Q15.
static const int16_t quarter[257] = {
    0, 201, 402, 603, 804, 1005, 1206, 1407, 1608, 1809, 2009, 2210,
    2410, 2611, 2811, 3012, 3212, 3412, 3612, 3811, 4011, 4210, 4410, 4609,
    4808, 5007, 5205, 5404, 5602, 5800, 5998, 6195, 6393, 6590, 6786, 6983,
    7179, 7375, 7571, 7767, 7962, 8157, 8351, 8545, 8739, 8933, 9126, 9319,
    9512, 9704, 9896, 10087, 10278, 10469, 10659, 10849, 11039, 11228, 11417, 11605,
    11793, 11980, 12167, 12353, 12539, 12725, 12910, 13094, 13279, 13462, 13645, 13828,
    14010, 14191, 14372, 14553, 14732, 14912, 15090, 15269, 15446, 15623, 15800, 15976,
    16151, 16325, 16499, 16673, 16846, 17018, 17189, 17360, 17530, 17700, 17869, 18037,
    18204, 18371, 18537, 18703, 18868, 19032, 19195, 19357, 19519, 19680, 19841, 20000,
    20159, 20317, 20475, 20631, 20787, 20942, 21096, 21250, 21403, 21554, 21705, 21856,
    22005, 22154, 22301, 22448, 22594, 22739, 22884, 23027, 23170, 23311, 23452, 23592,
    23731, 23870, 24007, 24143, 24279, 24413, 24547, 24680, 24811, 24942, 25072, 25201,
    25329, 25456, 25582, 25708, 25832, 25955, 26077, 26198, 26319, 26438, 26556, 26674,
    26790, 26905, 27019, 27133, 27245, 27356, 27466, 27575, 27683, 27790, 27896, 28001,
    28105, 28208, 28310, 28411, 28510, 28609, 28706, 28803, 28898, 28992, 29085, 29177,
    29268, 29358, 29447, 29534, 29621, 29706, 29791, 29874, 29956, 30037, 30117, 30195,
    30273, 30349, 30424, 30498, 30571, 30643, 30714, 30783, 30852, 30919, 30985, 31050,
    31113, 31176, 31237, 31297, 31356, 31414, 31470, 31526, 31580, 31633, 31685, 31736,
    31785, 31833, 31880, 31926, 31971, 32014, 32057, 32098, 32137, 32176, 32213, 32250,
    32285, 32318, 32351, 32382, 32412, 32441, 32469, 32495, 32521, 32545, 32567, 32589,
    32609, 32628, 32646, 32663, 32678, 32692, 32705, 32717, 32728, 32737, 32745, 32752,
    32757, 32761, 32765, 32766, 32767,
};
static int32_t param[PARAM_COUNT];
static uint32_t phase, increment;

static int32_t sine_q15(uint32_t p) {
    unsigned k = (p >> 22) & 511u;
    int32_t y = quarter[k > 256 ? 512-k : k];
    return p >> 31 ? -y : y;
}

// Q15 audio. Ten serial inserts, two per lane including the master.
static int32_t memory[14], env[4];
static uint32_t clock_count, step_no, kick, snare, bass, rng;
static unsigned cursor[4], repeat_size, repeat_pos;
static int16_t slice[4500];
static uint32_t lfo, sub;
static int32_t ring;
static int32_t clamp16(int32_t x) {
    return x > 32767 ? 32767 : x < -32767 ? -32767 : x;
}
// 54: x/3 without a library divide. Inputs are clamped so the product fits 32 bits.
static inline int32_t third(int32_t x){
    if(x>98301)x=98301;else if(x<-98301)x=-98301;
    return (x*21845)>>16;
}
static int32_t insert_fx(unsigned slot, int32_t x) {
    unsigned code = param[DT_FX + (slot>=12 && param[DT_INPUT]==1 ? slot-2 : slot)];
    int32_t mix = code & 255, y = x;
    switch (code >> 8) {
    case 1: y = clamp16(x*5); break;
    case 2: y = x*3;
        if (y>32767) y=65534-y;
        if (y< -32767) y=-65534-y;
        break;
    case 3: y = (x/2048)*2048; break;
    case 4: case 5:
        memory[slot] += (x-memory[slot]) >> 4;
        y = (code >> 8)==4 ? memory[slot] : clamp16(x-memory[slot]);
        break;
    case 6: y = x<0 ? -x : x; y = (y*3)>>1;
        memory[slot] += (y-memory[slot])>>8;
        y=clamp16(y-memory[slot]); break;
    default: return x;
    }
    return x + (((y-x)*mix)>>8);
}
static unsigned bypass50,alg50;
static int32_t pans50[4],goal50[4],side50;
static int32_t lane(unsigned i, int32_t x) {
    if(bypass50&(1u<<i))return x;
    return insert_fx(i*2+1,insert_fx(i*2,x));
}
// Four volatile pattern snapshots. Audio monitoring stays global.
typedef struct { uint8_t step,id; uint16_t value; } Motion;
typedef struct {
    uint16_t data[DT_INPUT-DT_MASK];
    uint8_t notes[128]; // 4 parts x 32 steps, 24 = root
    Motion events[96];
    uint8_t rule[24][2];
    unsigned count,valid;
} Pattern;
static Pattern bank[4], work;
static unsigned chain[16], used, chain_pos, queued, elapsed, rec_mode;
static const uint8_t voice_defaults[40]={
    128,255,0,192,255,128,32,0,
    128,255,0,128,255,128,32,0,
    128,255,0,192,255,128,32,0,
    128,255,0,96,255,0,32,0,
    0,255,0,255,32,255,64,255};
static uint32_t mod_phase[4],metal;
static int32_t tone_mem[4],rise[4];
static unsigned external,subtick,since_clock;
// Fixed memory, no allocation in the audio path. Data bank B is NOLOAD.
typedef struct {
    int8_t pcm[4][4096];
    int16_t echo[4501],comb[3][1103];
} AudioPool;
static AudioPool pool __attribute__((section(".dtpool"),aligned(4)));
static unsigned pitch_mul[4],ratchet[4],wait_frames[4],interval[4];
static uint32_t pitched(uint32_t hz,unsigned i){
    return (hz>>8)*pitch_mul[i];
}
static unsigned armed65,threshold65;
static unsigned loaded,cap,cap_n,upload_n,upload_slot,playpos[4],laps[4],fill;
static int32_t cap_acc,rolling94;
static int16_t history94[32];
static unsigned char speed71[4];
static unsigned shift71,upload72;
// Two companded samples per byte, low nibble first. Rate bits 0..1, packed bit 2.
static const int8_t levels95[16]={-128,-96,-70,-49,-32,-18,-8,-2,0,2,8,18,32,49,76,127};
static inline int read95(unsigned slot,unsigned pos){
    unsigned b=(uint8_t)pool.pcm[slot][pos>>1];
    return levels95[(b>>((pos&1)*4))&15];
}
static uint16_t length72[4];
static int pan82,dir82;
static unsigned echo_at,fx_clock,comb_at[3],echo_len,prev_bpm;
static int32_t wet,room,fx_acc,fx_acc_r,duck,low,detune,dry51=256;
static uint32_t chance_seed;
static const uint8_t extra_default[24]={
  0,0,255,128, 0,0,255,128, 0,0,255,128, 0,0,255,128,
  0,100,164,80,0,0,255,0};   // 61r2: delay 100 / room 80 so a part's Echo is heard at once (slots start off)
static void audio_init(void){
    unsigned i,k;
    for(i=0;i<4;i++){pitch_mul[i]=256;ratchet[i]=0;}
    for(i=0;i<24;i++)param[DT_EXTRA+i]=extra_default[i];
    for(i=0;i<4501;i++)pool.echo[i]=0;
    for(i=0;i<3;i++){comb_at[i]=0;for(k=0;k<1103;k++)pool.comb[i][k]=0;}
    pan82=0;dir82=-1;echo_at=fx_clock=prev_bpm=wet=room=fx_acc=fx_acc_r=duck=low=detune=0;
    armed65=cap=loaded=fill=upload_n=upload_slot=0;chance_seed=12345;
}
#include "transient73.h"
static void capture_sample(fract32 *in){
    unsigned id=(cap-1)&3;
    int x=cap>8?((in[0]>>17)+(in[1]>>17)):in?(in[(cap-1)>>2]>>16):0;
    if(armed65){
        if(x<(int)threshold65 && x>-(int)threshold65)return;
        armed65=0;loaded&=~(1u<<id);
    }
    // Two cascaded box filters before decimation. Ignore old ring on restart.
    unsigned width=4u<<shift71, h=cap_n&(width-1);
    if(!cap_n)rolling94=0;
    rolling94+=x-(cap_n>=width?history94[h]:0);
    history94[h]=x;
    cap_acc+=rolling94;
    if((++cap_n&((4u<<shift71)-1))==0){
        unsigned at=(cap_n>>(2+shift71))-1;
        unsigned bits=12+2*shift71;
        int q=(cap_acc+(1<<(bits-1)))>>bits;
        pool.pcm[id][at]=q>127?127:q;
        analyse73(id,at,pool.pcm[id][at],4096);
        cap_acc=0;
        if(cap_n==(16384u<<shift71)){length72[id]=4096;speed71[id]=shift71;loaded|=1u<<id;cap=0;}
    }
}
static int32_t blend_sample(unsigned i,int32_t original){
    int32_t *s=&param[DT_EXTRA+4*i];
    unsigned at=playpos[i],idx=at>>16,packed=speed71[i]>>2;
    int32_t value=0;
    if(!s[0]||!(loaded&(1u<<i)))return original;
    if(idx<(4096u<<packed) && idx<(((unsigned)s[2]+1)*16<<packed)){
        unsigned last=(4096u<<packed)-1,here=s[3]<64?last-idx:idx;
        int32_t a=packed?read95(i,here):pool.pcm[i][here],b=a;
        if(idx<last){here=s[3]<64?here-1:here+1;b=packed?read95(i,here):pool.pcm[i][here];}
        value=a*256+(((b-a)*(int32_t)(at&65535))>>8);
        playpos[i]+=pitched(s[3]<64?16384:4096+(s[3]-64)*192,i)>>(speed71[i]&3);
    }
    return original+(((value-original)*(s[0]+(s[0]>>7)))>>8);
}
static unsigned budget94=16;
#include "voice51.h"
// One row per exception. Address = step*4 + part, code zero frees a row.
static void exception(unsigned addr,unsigned code){
    unsigned k,free_row=24;
    for(k=0;k<24;k++){
        if(!work.rule[k][1])free_row=k;
        else if(work.rule[k][0]==addr){work.rule[k][1]=code;return;}
    }
    if(free_row<24 && code){work.rule[free_row][0]=addr;work.rule[free_row][1]=code;}
}
static unsigned rule_at(unsigned i,unsigned step){
    unsigned k;
    for(k=0;k<24;k++)if(work.rule[k][0]==step*4+i && work.rule[k][1])return work.rule[k][1];
    return 0;
}
static int permit(unsigned i,unsigned code){
    switch(code){
    case 1:return !(laps[i]&1);
    case 2:return laps[i]&1;
    case 3:return (laps[i]&3)==3;
    case 4:case 5:
        chance_seed=chance_seed*1664525u+1013904223u;
        return (chance_seed>>30)<(code==4?2u:3u);
    case 6:return fill;
    case 7:return !fill;
    default:return 1;
    }
}
// Late-frame guard. Sampled every 256 frames, never changes stored knobs.
static unsigned guard_hits,guard_windows,guard_mix=256;
static unsigned clean94;
static void reset94(void){
    clean94=guard_windows=guard_hits=0;guard_mix=256;budget94=16;
}
void module_deadlines(unsigned missed){
    // One window = 256 frames. Never evict existing voices. Stopped: no guard.
    if(!param[DT_RUN])return;
    if(missed)clean94=0;
    if(guard_hits>=3){
        if(missed)budget94=12;
        else if(++clean94>=48){
            clean94=0;
            if(budget94<16)budget94+=4;
            else guard_hits=guard_windows=0;
        }
        return;
    }
    guard_hits+=missed>3?3:missed;
    if(guard_hits>=3)budget94=12;
    else if(++guard_windows>=8)guard_windows=guard_hits=0;
}
unsigned module_guard(void){return guard_hits>=3;}
// 53: x is the dry master signal (tone and drive apply to it); feed is what enters
// the delay and room: legacy lanes plus the per-part send bus.
// 61: one tempo guard for every division by BPM (image, clock or host can hand in 0).
static unsigned bpm_safe(void){unsigned b=(unsigned)param[DT_BPM];return b<40u?40u:b>300u?300u:b;}
static unsigned fx_wipe,fx_quiet;
static int32_t space_fx(int32_t x,int32_t feed_in,int32_t room_in){
    static const unsigned size[3]={733,907,1103};
    int32_t *p=&param[DT_BUS];
    unsigned i;
    if(p[6]!=255){low+=((x-low)*(p[6]+1))>>8;x=low;}else low=x;
    if(p[7])x=clamp16(x+((x*p[7])>>6));
    if(guard_hits>=3){if(guard_mix)guard_mix--;}else if(guard_mix<256)guard_mix++;
    dry51=256;
    // 61r2: no echo input for 2 s = tails long gone: sleep (levels now default on, most parts send nothing).
    if(feed_in||room_in)fx_quiet=0;else if(fx_quiet<96000u)fx_quiet++;
    if(!guard_mix || (!p[1]&&!p[3]) || fx_quiet>=96000u){
        // 61: while the tails are off, clear the buffers a word at a time so turning
        // them back on starts silent instead of replaying a stale echo.
        unsigned w=fx_wipe;
        pool.echo[w]=0; if(w<1103){pool.comb[2][w]=0; if(w<907)pool.comb[1][w]=0; if(w<733)pool.comb[0][w]=0;}
        fx_wipe=w+1>=4501u?0:w+1;
        pan82=0;dir82=-1;wet=room=fx_acc=fx_acc_r=0;
        return x;
    }
    fx_acc+=feed_in;fx_acc_r+=room_in;
    if(++fx_clock==4){
        int32_t feed=fx_acc>>2,rfeed=fx_acc_r>>2,r=0;
        fx_acc=fx_acc_r=0;fx_clock=0;
        if(prev_bpm!=(unsigned)param[DT_BPM]){
            prev_bpm=param[DT_BPM];echo_len=360000u/(prev_bpm<80u?80u:prev_bpm);if(echo_len>4500u)echo_len=4500u;
            if(echo_at>=echo_len)echo_at=0;
        }
        wet=pool.echo[echo_at];
        pool.echo[echo_at]=clamp16(feed+((wet*p[2]*3)>>10));
        // Reverse once per delay period. Ramp across 128 output frames.
        if(pan82!=dir82*128)pan82+=dir82*8;
        if(++echo_at>=echo_len){echo_at=0;dir82=-dir82;}
        for(i=0;i<3;i++){
            int32_t z=pool.comb[i][comb_at[i]];
            pool.comb[i][comb_at[i]]=clamp16(rfeed+((z*(155+12*(int)i))>>8));
            r+=z;
            if(++comb_at[i]>=size[i])comb_at[i]=0;
        }
        room=third(r);
    }
    int32_t tail=(wet*p[1]+room*p[3])>>9;
    if(guard_mix<256)tail=(tail*(int32_t)guard_mix)>>8;
    // Keep the room centered. The side signal cancels on mono fold-down.
    int32_t spread=((wet*p[1])>>9)*pan82>>8;
    if(guard_mix<256)spread=(spread*(int32_t)guard_mix)>>8;
    side50+=mix51>=128?spread:(spread*mix51)>>7;
    if(mix51==128)return clamp16(x+tail);
    // 56: master dry/wet. 0 dry only, 128 both full, 255 wet only.
    dry51=mix51<=128?256:(255-mix51)*2;
    return clamp16(((x*dry51)>>8)+((tail*(mix51>=128?256:mix51*2))>>8));
}

static unsigned span(void){
    unsigned k,n=1;
    for(k=0;k<4;k++) if(param[DT_LEN+k]>(int)n)n=param[DT_LEN+k];
    return n;
}
static void recall(unsigned slot){
    unsigned k;
    if(slot>=4 || !bank[slot].valid)return;
    work=bank[slot];
    for(k=DT_MASK;k<DT_INPUT;k++)param[k]=work.data[k-DT_MASK];
    for(k=0;k<4;k++){cursor[k]=laps[k]=ratchet[k]=0;playpos[k]=4096u<<16;}
    elapsed=step_no=0;
}
static void advance_set(void){
    unsigned k;
    if(elapsed>=span()){
        elapsed=0;
        if(queued){recall(queued-1);queued=0;}
        else if(param[DT_LIVE] && used){
            chain_pos=(chain_pos+1)%used;
            recall(chain[chain_pos]);
        }
    }
    for(k=0;k<work.count;k++){
        Motion *m=&work.events[k];
        if(m->step==elapsed)param[m->id]=m->value;
    }
    elapsed++;
}
static void record_change(unsigned id,unsigned v){
    unsigned k,step=elapsed?elapsed-1:0;
    if(!param[DT_RUN] || !param[DT_RECORD] || id<DT_WAVE || id>=DT_INPUT)return;
    if(rec_mode==1 && ((id>=DT_FX && id<DT_VOICE)||(id>=DT_BUS && id<DT_DEST)))return;
    if(rec_mode==2 && (id<DT_FX || (id>=DT_GAIN && id<DT_BUS)||id>=DT_DEST))return;
    if(rec_mode==3 && (id<DT_GAIN || id>=DT_VOICE))return;
    for(k=0;k<work.count;k++)
        if(work.events[k].id==id && work.events[k].step==step)break;
    if(k==96)return;
    if(k==work.count)work.count++;
    work.events[k].step=step;work.events[k].id=id;work.events[k].value=v;
}
static void set_command(unsigned id,unsigned v){
    unsigned k;
    switch(id){
    case DT_SAVE:
        if(v>=4)return;
        for(k=DT_MASK;k<DT_INPUT;k++)work.data[k-DT_MASK]=param[k];
        work.valid=1; bank[v]=work; break;
    case DT_LAUNCH:
        if(v>=4 || !bank[v].valid)return;
        param[DT_LIVE]=0;
        if(param[DT_RUN])queued=v+1; else recall(v);
        break;
    case DT_APPEND: if(v<4 && bank[v].valid && used<16)chain[used++]=v;break;
    case DT_CLEAR: used=chain_pos=queued=param[DT_LIVE]=0;break;
    case DT_LIVE:
        queued=0;param[DT_LIVE]=v && used;
        if(param[DT_LIVE]){chain_pos=0;if(param[DT_RUN])queued=chain[0]+1;else recall(chain[0]);}
        break;
    case DT_TOGGLE:
        if(v<256 && (v>>2)<(unsigned)param[DT_LEN+(v&3)])
            param[DT_MASK+(v>>6)*4+(v&3)]^=1u<<((v>>2)&15);
        break;
    case DT_SCOPE: if(v<4)rec_mode=v;break;
    case DT_ERASE: work.count=0;break;
    case DT_RECORD: param[id]=!!v;break;
    case DT_MIX: case DT_TYPE:
        k=v>>8;
        if(k>=14 || (id==DT_TYPE && (v&255)>6))return;
        k+=DT_FX;
        param[k]=id==DT_MIX?(param[k]&0xff00)|(v&255):(param[k]&255)|((v&7)<<8);
        record_change(k,param[k]); break;
    }
}

// Equal temperament Q8, used only at trigger time.
static const uint16_t tune[49]={64,68,72,76,81,85,91,96,102,108,114,121,128,136,144,152,161,171,181,192,203,215,228,242,256,271,287,304,323,342,362,384,406,431,456,483,512,542,575,609,645,683,724,767,813,861,912,967,1024};
static void fire(unsigned i){
    playpos[i]=(unsigned)param[DT_EXTRA+4*i+1]<<20;
    env[i]=32767;rise[i]=0;
    if(i==0){ring=32767;sub=0;}
}
static unsigned arm_clock;
// 54: the four legacy lanes sleep while the transport runs and nothing of theirs
// sounds: no envelope, no ring, no sample blend, no live voice. After 0.1 s of
// silence (filters settled) their per-sample synthesis is skipped; the clock,
// step advance and fire() keep running, so the next step wakes them at once.
#ifndef LEGACY_GATE
#define LEGACY_GATE 1
#endif
static unsigned legacy_quiet;
static int legacy_idle(int32_t live){
    unsigned i;
    if(env[0]|env[1]|env[2]|env[3] || ring>0 || live>7 || live<-7){legacy_quiet=0;return 0;}
    for(i=0;i<4;i++){
        int32_t *s=&param[DT_EXTRA+4*i];
        if(s[0] && (loaded&(1u<<i)) && (playpos[i]>>16)<4096 && (playpos[i]>>16)<((unsigned)s[2]+1)*16){legacy_quiet=0;return 0;}
    }
    if(legacy_quiet<4800){legacy_quiet++;return 0;}
    for(i=0;i<4;i++){tone_mem[i]=0;pans50[i]=goal50[i];}
    ring=0;duck=0;
    return 1;
}
static int32_t beat(int32_t live) {
    int32_t signal[4], noise, sum=0;
    unsigned i;
    side50=0;
    if (!param[DT_RUN]) {
        // Stopped: auditioned parts still pass the master inserts and space FX.
        int32_t in=lane(2,live),x=clamp16(in+vmid51);
        side50=vside51;
        dry51=256;
        if(!(bypass50&16))x=space_fx(lane(4,x),clamp16(in+vsend51),clamp16(in+vroom51));
        return clamp16(x+((vclean51*dry51)>>8));
    }
    for(i=0;i<4;i++)if(ratchet[i] && !--wait_frames[i]){
        fire(i);ratchet[i]--;wait_frames[i]=interval[i];
    }
    if (!arm_clock && clock_count>=SAMPLERATE*15) {
        advance_set();
        clock_count-=SAMPLERATE*15;
        for(i=0;i<4;i++) {
            unsigned n=cursor[i];
            unsigned code=rule_at(i,n);
            ratchet[i]=0;
            if((param[DT_MASK+i+4*(n>>4)] & (1u<<(n&15))) && permit(i,code)){
                pitch_mul[i]=code==9?128:code==10?304:code==11?384:code==12?512:256;
                if(code==13 || code==14){
                    unsigned count=code==13?2:4;
                    ratchet[i]=count-1;
                    interval[i]=wait_frames[i]=(SAMPLERATE*15u/bpm_safe())/count;
                }
                if(n<32)pitch_mul[i]=(pitch_mul[i]*tune[work.notes[4*n+i]]+128)>>8;
                fire(i);
            }
            if(n+1>=(unsigned)param[DT_LEN+i])laps[i]++;
            cursor[i]=n+1>=(unsigned)param[DT_LEN+i]?0:n+1;
        }
        repeat_pos=0;
        repeat_size=(param[DT_REPEAT] && (step_no&7)==7) ?
            (SAMPLERATE*15u/bpm_safe())>>param[DT_REPEAT] : 0;
        step_no=(step_no+1)&63;
    }
    if(arm_clock)clock_count=0;else if(!external)clock_count+=param[DT_BPM];
    else if(since_clock<48000)since_clock++;
    if(LEGACY_GATE && legacy_idle(live)){
        // Asleep: only the free-running phases move, so the next hit starts exactly
        // where it would have.
        rng=rng*1664525u+1013904223u;
        kick+=pitched(1840000u+param[DT_VOICE]*20000u,0);
        snare+=pitched(4100000u+param[DT_VOICE+8]*100000u,1);
        bass+=pitched(900000u+param[DT_VOICE+16]*25000u,2);
        sub+=pitched(1377053u+param[DT_VOICE]*20000u,0);
        lfo+=22370u+param[DT_RATE]*4096u;
        if(param[DT_BUS+4])detune=(int32_t)((uint32_t)detune+pitched(900000u+param[DT_VOICE+16]*25000u,2)+param[DT_BUS+4]*180u);
        metal+=pitched(80000000u+param[DT_VOICE+24]*3000000u,3);
        for(i=0;i<4;i++)mod_phase[i]+=22370u+param[DT_VOICE+8*i+6]*4096u;
        goto mixdown;
    }

    rng=rng*1664525u+1013904223u;
    noise=(int32_t)(rng>>16)-32768;
    kick+=pitched(1840000u+param[DT_VOICE]*20000u,0)+
        (((uint32_t)(env[0]*env[0])>>14)*(unsigned)param[DT_VOICE+5]*2u);
    snare+=pitched(4100000u+param[DT_VOICE+8]*100000u,1);
    bass+=pitched(900000u+param[DT_VOICE+16]*25000u,2);
    sub+=pitched(1377053u+param[DT_VOICE]*20000u,0);
    if(ring>0) ring-=1+(ring>>(10+(param[DT_RING]>>6)));
    lfo+=22370u+param[DT_RATE]*4096u;
    signal[0]=sine_q15(kick);
    if(param[DT_BUS]) {
        int32_t key=signal[0]*env[0]>>15;
        if(key<0)key=-key;
        duck+=(key-duck)>>(key>duck?4:11);
    }else duck=0;
    signal[1]=!env[1]?0:(noise*param[DT_VOICE+13]+sine_q15(snare)*(256-param[DT_VOICE+13]))>>8;

    if(!env[2])signal[2]=0;
    else if(alg50){
        // Bounded Q15 modulators. Lane shape sets the index, tone filters downstream.
        int32_t x=sine_q15(bass), index=param[DT_VOICE+21]*96;
        if(alg50==1)signal[2]=clamp16(x+x/2);
        else if(alg50==2)signal[2]=sine_q15(bass+(uint32_t)(sine_q15(bass*2u+lfo)*index));
        else {
            int32_t c=sine_q15(bass*3u+(uint32_t)(sine_q15(bass*5u)*index));
            int32_t b=sine_q15(bass*2u+(uint32_t)(c*index));
            signal[2]=sine_q15(bass+(uint32_t)(b*index));
        }
    }else if(param[DT_WAVE]) {
        int32_t morph=param[DT_WAVE]+((sine_q15(lfo)*param[DT_DEPTH])>>15);
        int32_t fundamental=sine_q15(bass);
        int32_t bright=third(fundamental+sine_q15(3u*bass)+sine_q15((4u+(param[DT_VOICE+21]>>6))*bass));
        if(morph<0) morph=0;
        if(morph>255) morph=255;
        signal[2]=fundamental+(((bright-fundamental)*morph)>>8);
    }else{
        signal[2]=sine_q15(bass+(uint32_t)(sine_q15(bass*(1u+(param[DT_VOICE+21]>>6)))*env[2]));
    }
    if(param[DT_BUS+4]){
        detune=(int32_t)((uint32_t)detune+pitched(900000u+param[DT_VOICE+16]*25000u,2)+param[DT_BUS+4]*180u);
        if(env[2])signal[2]+=((sine_q15((uint32_t)detune)-signal[2])*param[DT_BUS+4])>>9;
    }
    metal+=pitched(80000000u+param[DT_VOICE+24]*3000000u,3);
    signal[3]=!env[3]?0:(noise*(256-param[DT_VOICE+29])+sine_q15(metal)*param[DT_VOICE+29])>>9;
    for(i=0;i<4;i++){
        int32_t *ctl=&param[DT_VOICE+8*i];
        int32_t v=(blend_sample(i,signal[i])*env[i])>>15;
        int32_t tone=ctl[4];
        if(ctl[7] && param[DT_DEST+i]){
            tone+=(sine_q15(mod_phase[i])*ctl[7])>>15;
            if(tone<0)tone=0;
            if(tone>255)tone=255;
        }
        if(rise[i]<32767){
            rise[i]+=32768>>((ctl[2]+15)>>4 > 14 ? 14 : (ctl[2]+15)>>4);
            if(rise[i]>32767)rise[i]=32767;
        }
        if(i==0) v=clamp16(v+((((sine_q15(sub)*ring)>>15)*param[DT_RING])>>8));
        if(ctl[2])v=(v*rise[i])>>15;
        if(tone<255){
            tone_mem[i]+=((v-tone_mem[i])*(tone+1))>>8;
            v=tone_mem[i];
        }else tone_mem[i]=v;
        mod_phase[i]+=22370u+ctl[6]*4096u;
        if(ctl[7]&&!param[DT_DEST+i])v=(v*(256-(((32767-sine_q15(mod_phase[i]))*ctl[7])>>16)))>>8;
        v=(v*(ctl[1]+(ctl[1]>>7)))>>8;
        if(i==2) v=clamp16(v+live);
        v=lane(i,v);
        if(i && duck>4096)v=(v*(32768-(((duck-4096)*param[DT_BUS])>>8)))>>15;
        // Smooth balance. Centre retains the original mono path exactly.
        pans50[i]+=(goal50[i]-pans50[i])/64;
        int32_t slope=pans50[i]/256;
        int32_t delta=(v*slope)>>8;
        sum+=v-(slope<0?-delta:delta);
        side50+=delta;
        if(env[i]>0) env[i]-=1+(env[i]>>(6+(ctl[3]>>5)));
    }
    sum=third(sum);
    side50=third(side50);
mixdown:
    {int32_t feed=clamp16(sum+vsend51),rfeed=clamp16(sum+vroom51);
    sum=clamp16(sum+vmid51);
    side50+=vside51;
    dry51=256;
    if(!(bypass50&16))sum=space_fx(lane(4,sum),feed,rfeed);
    sum=clamp16(sum+((vclean51*dry51)>>8));}
    if(repeat_size) {
        if(repeat_pos<repeat_size) slice[repeat_pos]=sum;
        else {sum=slice[repeat_pos-repeat_size];side50=0;}
        if(++repeat_pos>=2*repeat_size) repeat_pos=repeat_size;
    }
    return sum;
}

// DGT4: 6 sectors, little endian. Header + four slots + working pattern.
// Transfer via indexed module messages only when the sequencer is stopped.
#define DT_IO_CMD 0x4000
#define DT_IO_DATA 0x4100
#define DT_BYTES 3072
static uint8_t image[DT_BYTES];
static unsigned io_status, received;
static void put16(unsigned n,unsigned v){image[n]=v; image[n+1]=v>>8;}
static unsigned get16(unsigned n){return image[n]|((unsigned)image[n+1]<<8);}
// CRC-32 (zlib), four bits per step: same result, a quarter of the work, so a
// pattern snapshot while stopped no longer stalls the audio loop for many frames.
static const uint32_t crc_nib[16]={
    0x00000000u,0x1db71064u,0x3b6e20c8u,0x26d930acu,0x76dc4190u,0x6b6b51f4u,0x4db26158u,0x5005713cu,
    0xedb88320u,0xf00f9344u,0xd6d6a3e8u,0xcb61b38cu,0x9b64c2b0u,0x86d3d2d4u,0xa00ae278u,0xbdbdf21cu};
static uint32_t checksum(void){
    uint32_t c=0xffffffffu;
    unsigned i;
    for(i=0;i<DT_BYTES-4;i++){
        c^=image[i];
        c=(c>>4)^crc_nib[c&15];
        c=(c>>4)^crc_nib[c&15];
    }
    return ~c;
}
static void seal(void){
    uint32_t c=checksum();
    put16(DT_BYTES-4,c);put16(DT_BYTES-2,c>>16);
}
// DGT4 packs 6 step, 7 parameter and 11 value bits into each motion.
static Motion unpack_motion(unsigned n,unsigned k){
    if(image[3]<'4'){
        unsigned j=n+112+4*k;
        if(image[j+1]>=DT_INPUT-DT_MASK)return (Motion){0,0,0};
        return (Motion){image[j],DT_MASK+image[j+1],get16(j+2)};
    }
    unsigned j=n+112+3*k,x=get16(j)|((unsigned)image[j+2]<<16);
    return (Motion){x&63,DT_MASK+((x>>6)&127),x>>13};
}
static unsigned unpack_note(unsigned n,unsigned k){
    return image[3]<'4'?24:(get16(n+400+3*(k/4))>>(6*(k%4)) |
        ((unsigned)image[n+402+3*(k/4)]<<16)>>(6*(k%4)))&63;
}
static void snapshot(unsigned generation){
    unsigned i,k,n;
    for(i=0;i<DT_BYTES;i++) image[i]=0;
    image[0]='D';image[1]='G';image[2]='T';image[3]='4';
    put16(4,generation);put16(6,param[DT_BPM]);image[8]=used;image[9]=rec_mode;
    for(i=0;i<used;i++)image[10+i]=chain[i];
    for(i=0;i<5;i++){
        Pattern *p=i==4?&work:&bank[i];
        if(i<4 && !p->valid)continue;
        n=512*(i+1);
        image[n]=1;image[n+1]=p->count;
        for(k=0;k<DT_VOICE-DT_MASK;k++)
            put16(n+2+2*k,i==4?param[DT_MASK+k]:p->data[k]);
        for(k=0;k<40;k++)
            image[32+40*i+k]=i==4?param[DT_VOICE+k]:p->data[DT_VOICE-DT_MASK+k];
        for(k=0;k<24;k++){
            image[256+48*i+k]=i==4?param[DT_EXTRA+k]:p->data[DT_EXTRA-DT_MASK+k];
            image[280+48*i+k]=p->rule[k][0];
            image[n+88+k]=p->rule[k][1];
        }
        for(k=0;k<4;k++)image[n+496+k]=i==4?param[DT_DEST+k]:p->data[DT_DEST-DT_MASK+k];
        for(k=0;k<p->count;k++){
            Motion *m=&p->events[k];
            unsigned j=n+112+3*k,x=m->step|((m->id-DT_MASK)<<6)|(m->value<<13);
            put16(j,x);image[j+2]=x>>16;
        }
        for(k=0;k<128;k+=4){
            unsigned j=n+400+3*(k/4);
            unsigned x=p->notes[k]|(p->notes[k+1]<<6)|(p->notes[k+2]<<12)|(p->notes[k+3]<<18);
            put16(j,x);image[j+2]=x>>16;
        }
    }
    seal();
}
static int legal(unsigned id,unsigned v){
    if(id<DT_LEN)return 1;
    if(id<DT_WAVE)return v>=1 && v<=64;
    if(id==DT_REPEAT)return v<=3;
    if(id>=DT_FX && id<DT_GAIN)return v<7*256;
    return v<=255;
}
static int valid_image(void){
    unsigned i,k,n;
    if(image[0]!='D'||image[1]!='G'||image[2]!='T'||(image[3]!='1'&&image[3]!='2'&&image[3]!='3'&&image[3]!='4'))return 0;
    if(checksum()!=(get16(DT_BYTES-4)|((uint32_t)get16(DT_BYTES-2)<<16)))return 0;
    if(get16(6)<80||get16(6)>240||image[8]>16||image[9]>3)return 0;
    for(i=0;i<image[8];i++)
        if(image[10+i]>=4||image[512*(1+image[10+i])]!=1)return 0;
    for(i=0;i<5;i++){
        n=512*(i+1);
        if(image[n]>1||image[n+1]>96||(i==4&&!image[n]))return 0;
        if(!image[n])continue;
        for(k=0;k<128;k++)if(unpack_note(n,k)>48)return 0;
        for(k=0;k<DT_VOICE-DT_MASK;k++)
            if(!legal(DT_MASK+k,get16(n+2+2*k)))return 0;
        if(image[3]>='3')for(k=0;k<24;k++)if(image[n+88+k]>14)return 0;
        for(k=0;k<image[n+1];k++){
            Motion m=unpack_motion(n,k);
            if(m.step>=64||m.id<DT_WAVE||m.id>=DT_INPUT||!legal(m.id,m.value))return 0;
        }
    }
    return 1;
}
static void restore(void){
    unsigned i,k,n;
    for(i=0;i<5;i++){
        Pattern *p=i==4?&work:&bank[i];
        n=512*(i+1);p->valid=image[n];p->count=image[n+1];
        if(!p->valid)continue;
        for(k=0;k<DT_VOICE-DT_MASK;k++){
            p->data[k]=get16(n+2+2*k);
            if(i==4)param[DT_MASK+k]=p->data[k];
        }
        for(k=0;k<40;k++){
            unsigned val=image[3]=='1'?voice_defaults[k]:image[32+40*i+k];
            p->data[DT_VOICE-DT_MASK+k]=val;
            if(i==4)param[DT_VOICE+k]=val;
        }
        for(k=0;k<24;k++){
            unsigned val=image[3]>='3'?image[256+48*i+k]:extra_default[k];
            p->data[DT_EXTRA-DT_MASK+k]=val;
            if(i==4)param[DT_EXTRA+k]=val;
            p->rule[k][0]=image[280+48*i+k];
            p->rule[k][1]=image[3]>='3'?image[n+88+k]:0;
        }
        for(k=0;k<4;k++){
            unsigned val=image[3]>='3'?(image[n+496+k]&1):0;
            p->data[DT_DEST-DT_MASK+k]=val;
            if(i==4)param[DT_DEST+k]=val;
        }
        for(k=0;k<p->count;k++)p->events[k]=unpack_motion(n,k);
        for(k=0;k<128;k++)p->notes[k]=unpack_note(n,k);
    }
    param[DT_BPM]=get16(6);if(param[DT_BPM]<40||param[DT_BPM]>300)param[DT_BPM]=120;used=image[8];rec_mode=image[9];
    for(i=0;i<used;i++)chain[i]=image[10+i];
    param[DT_INPUT]=param[DT_RECORD]=param[DT_LIVE]=0;
    queued=chain_pos=elapsed=0;
    external=subtick=since_clock=0;
}
static void transfer(unsigned id,unsigned v){
    if(param[DT_RUN]){io_status=0;return;}
    if(id==DT_IO_CMD){
        if((v>>16)==1){snapshot(v);io_status=1;}
        else if(v==2){received=0;io_status=2;}
        else if(v==3 && io_status==2 && received==DT_BYTES){
            if(!valid_image()){io_status=4;return;}
            restore();io_status=3;
        }else io_status=0;
    }else if(io_status==2 && received<DT_BYTES && id==DT_IO_DATA+received/2 && v<=65535){
        put16(received,v);received+=2;
    }else io_status=0;
}

// Q14 state-variable filter for the live four-operator voice.
// f <= 0.875, damping 0.25..1.25, state bounded before feedback.
static int32_t lp_state,bp_state,coeff,coeff_goal;
static inline int32_t live_filter(int32_t x){
    int32_t lp=lp_state,bp=bp_state;
    int32_t damping=4096+((uint32_t)param[PARAM_RES]>>17);
    int32_t hp;
    int32_t delta=coeff_goal-coeff;
    coeff+=delta>0?(delta+63)>>6:-((-delta+63)>>6);
    lp=clamp16(lp+((coeff*bp)>>14));
    hp=clamp16(x-lp-((bp*damping)>>14));
    bp=clamp16(bp+((coeff*hp)>>14));
    lp_state=lp;bp_state=bp;
    return param[PARAM_FILTER_TYPE]==1?hp:param[PARAM_FILTER_TYPE]==2?bp:lp;
}

#include "stream96.h"
void module_set_param(uint16_t i, int32_t v) {
    if(i==0x3a00){if(!v)reset96();else if(v==1)end96=1;return;}
    if(i==0x3a01){if(queued96()<=254&&!end96){fifo96[wr96++&255]=(int16_t)v;fifo96[wr96++&255]=(int16_t)((unsigned)v>>16);}else rejected96++;return;}
    if(i==0x3129){curve68=v&3;return;}
    if(i==0x3127){trim65[v&15]=((unsigned)v>>4)&0xffffff;return;}
    if(i==0x3123){master64((unsigned)v);return;}
    if(i==0x3122){config63((unsigned)v);return;}
    if(i==V51_HIT){v51_hit((unsigned)v);return;}
    if(i==V51_PARAM){v51_param((unsigned)v);return;}
    if(i==V51_MASTER){
        if(((unsigned)v>>8)==0)lim51=v&1;
        else if(((unsigned)v>>8)==1)v51_all_off();
        else if(((unsigned)v>>8)==2 && (v&255)>=4 && (v&255)<=16){cap51=v&255;schedule63(16);}  // 53: voice cap
        else if(((unsigned)v>>8)==3)mix51=v&255;                              // 56: master dry/wet
        else if(((unsigned)v>>16)==1)fxd51=(uint16_t)v;                       // 56: FX slots
        else if(((unsigned)v>>16)==2)fxr51=(uint16_t)v;
        else if(((unsigned)v>>16)==3)fxm51=(uint16_t)v;
        else if(((unsigned)v>>16)==4 && ((v>>8)&15)<4)lfo51[(v>>12)&15][(v>>8)&3]=v&255;   // 56: LFO
        else if(((unsigned)v>>16)==5)xf51=v&255;                              // 59: A/B crossfader
        else if(((unsigned)v>>16)==6)duck51=v&255;                            // 61r2: kick duck depth
        return;
    }
    if(i==0x3112){
        if(arm_clock && param[DT_RUN] && (unsigned)v<32){
            unsigned k;
            elapsed=v+1;
            for(k=0;k<work.count;k++)if(work.events[k].step==v)
                param[work.events[k].id]=work.events[k].value;
            repeat_pos=0;
            repeat_size=(param[DT_REPEAT] && (v&7)==7 && param[DT_BPM]>=80) ?
                (SAMPLERATE*15u/bpm_safe())>>param[DT_REPEAT]:0;
            if(repeat_size>4500)repeat_size=0;
        }
        return;
    }
    if(i==0x3113){if((unsigned)v<1024)goal50[v>>8]=((v&255)-128)*256;return;}
    if(i==0x3115){alg50=v&3;return;}
    if(i==0x3114){bypass50=v&31;return;}
    if(i==0x3110){
        module_set_param(DT_RUN,!!v);arm_clock=!!v;
        if(!v)v51_all_off();
        unsigned j; for(j=0;j<4;j++)env[j]=0;
        return;
    }
    if(i==0x3111){
        unsigned lane_id=v&3, note=(v>>2)&63, level=(v>>8)&127;
        if(!arm_clock||note>48||!level)return;
        pitch_mul[lane_id]=tune[note];fire(lane_id);
        env[lane_id]=level*258;
        return;
    }
    if(i==DT_RUN)arm_clock=0;
    if(i==PARAM_CUTOFF){
        int32_t hz=v>>16;
        if(hz<30)hz=30;
        if(hz>6680)hz=6680;
        coeff_goal=(hz*2196)>>10;
    }
    if(i==PARAM_RES && v<0)v=0;
    if(i==PARAM_FILTER_TYPE && (unsigned)v>2)return;

    if(i>=DT_IO_CMD){transfer(i,v);return;}
    if(i==0x3105){
        if((unsigned)v<49*128u)work.notes[v&127]=v>>7;
        return;
    }
    if(i==0x3100){if((unsigned)v<3840)exception(v&255,v>>8);return;}
    if(i==0x3101){fill=!!v;return;}
    if(i==0x3128){
        if(!v){if(armed65)cap=armed65=0;return;}
        if(!upload_slot && (!cap||armed65) && (v&15)<=12 && (v&15)){
            shift71=((unsigned)v>>8)&3;
            cap=v&15;threshold65=((v>>4)&15)*1024;armed65=1;cap_n=cap_acc=0;
        }
        return;
    }
    if(i==0x3102){if(cap||upload_slot)return;armed65=0;
        upload_slot=0;
        if((unsigned)v<8){shift71=0;cap=v+1;cap_n=cap_acc=0;loaded&=~(1u<<(v&3));}
        return;
    }
    if(i==0x3103){loaded&=~(v&15);cap=upload_slot=0;return;}
    if(i==0x3104||i==0x312a){
        unsigned meta=i==0x312a?(unsigned)v>>2:4096;
        if(i==0x312a){if(cap||(meta&8191)<64||(meta&8191)>4096||(meta>>13)>7)return;v&=3;}
        if((unsigned)v<4&&!cap&&!param[DT_RUN]){
            upload72=meta;
            cap=0;upload_slot=v+1;upload_n=0;loaded&=~(1u<<v);
        }
        return;
    }
    if(i>=0x3200&&i<0x3a00){
        if(upload_slot && i==0x3200+upload_n/2 && !param[DT_RUN]){
            int8_t *dst=pool.pcm[upload_slot-1];
            dst[upload_n++]=(int8_t)v;dst[upload_n++]=(int8_t)(v>>8);
            analyse73(upload_slot-1,upload_n-2,upload72&32768?levels95[dst[upload_n-2]&15]:dst[upload_n-2],upload72&8191);
            analyse73(upload_slot-1,upload_n-1,upload72&32768?levels95[dst[upload_n-1]&15]:dst[upload_n-1],upload72&8191);
            if(upload_n==4096){length72[upload_slot-1]=upload72&8191;speed71[upload_slot-1]=upload72>>13;loaded|=1u<<(upload_slot-1);upload_slot=0;}
        }else upload_slot=0;
        return;
    }
    if(i==0x3001){
        unsigned k;
        if((unsigned)v<4 && bank[v].valid)
            for(k=DT_VOICE;k<DT_INPUT;k++)param[k]=bank[v].data[k-DT_MASK];
        return;
    }
    if(i==0x3000){
        if(v==0xfa){module_set_param(DT_RUN,1);external=1;clock_count=subtick=since_clock=0;}
        else if(v==0xfc){param[DT_RUN]=0;clock_count=0;since_clock=0;}
        else if(v==0xfb){external=1;param[DT_RUN]=1;io_status=0;}
        else if(v==0xf8&&external&&param[DT_RUN]){
            if(since_clock>=500&&since_clock<=1500)param[DT_BPM]=120000u/since_clock;
            since_clock=0;
            if(!subtick)clock_count=SAMPLERATE*15;
            subtick=(subtick+1)%6;
        }
        return;
    }
    if(i==DT_RUN){upload_slot=0;external=subtick=since_clock=io_status=0;}
    if (i >= PARAM_COUNT) return;
    if(i>=DT_SAVE){set_command(i,v);return;}
    if(i==DT_INPUT && (unsigned)v>2)return;
    if(i>=DT_FX && i<DT_GAIN && (unsigned)v>=1792)return;
    if(i>=DT_GAIN && i<DT_INPUT && (unsigned)v>255)return;
    if (i==DT_BPM && (v<80 || v>240)) return;
    if(i>=DT_LEN && i<DT_LEN+4) {
        if(v<1 || v>64) return;
        if(cursor[i-DT_LEN]>=(unsigned)v) cursor[i-DT_LEN]=0;
    }
    if(i>=DT_WAVE && i<=DT_RING && (v<0 || v>255)) return;
    if(i==DT_REPEAT && (v<0 || v>3)) return;
    if (i==DT_RUN) {
        unsigned k;
        reset94();
        elapsed=queued=chain_pos=0;
        if(v && param[DT_LIVE] && used)recall(chain[0]);
        clock_count=SAMPLERATE*15;
        step_no=kick=bass=snare=lfo=sub=repeat_size=repeat_pos=0;
        ring=0;
        for(k=0;k<4;k++){
            cursor[k]=laps[k]=ratchet[k]=wait_frames[k]=0;
            pitch_mul[k]=256;playpos[k]=4096u<<16;
        }
        for(k=0;k<4;k++) env[k]=0;
    }
    record_change(i,v);
    param[i] = v;
    if (i == PARAM_FREQ || i == PARAM_TUNE) {
        // Q16 Hz times Q16 tuning, converted to phase increment.
        uint64_t f = (uint32_t)param[PARAM_FREQ];
        increment = (uint32_t)((f * (uint32_t)param[PARAM_TUNE]) / SAMPLERATE);
    }
    if (i == PARAM_OSC_PHASE) phase = (uint32_t)v;
}

void module_init(void) {
    reset96();
    unsigned i;
    for (i=0; i<PARAM_COUNT; ++i) param[i]=0;
    lp_state=bp_state=0;coeff=coeff_goal=14326;
    reset94();audio_init();
    v51_init();init64();
    for(i=0;i<128;i++)work.notes[i]=24;
    for(i=0;i<24;i++)work.rule[i][1]=0;
    work.count=rec_mode=used=0;
    for(i=0;i<4;i++)bank[i].valid=0;
    param[DT_PAN]=param[DT_PAN+1]=128;
    param[DT_GAIN]=param[DT_GAIN+1]=64;
    for(i=0;i<40;i++)param[DT_VOICE+i]=voice_defaults[i];
    for(i=0;i<4;i++)rise[i]=tone_mem[i]=mod_phase[i]=0;
    metal=0;
    phase=0;
    rng=11;
    for(i=0;i<14;i++) memory[i]=0;
    module_set_param(DT_RUN,0);
    param[DT_BPM]=174;
    param[DT_MASK]=0x441;
    param[DT_MASK+1]=0x1210;
    param[DT_MASK+2]=0xc9a4;
    param[DT_MASK+3]=0xdd5d;
    param[DT_MASK+4]=0x2441;
    param[DT_MASK+5]=0x9210;
    param[DT_MASK+6]=0x49ac;
    param[DT_MASK+7]=0xf55d;
    for(i=0;i<4;i++) param[DT_LEN+i]=32;
    param[DT_RING]=112;
    param[DT_RATE]=24;
    param[DT_DEPTH]=100;
    param[DT_FX]=0x155;
    param[DT_FX+4]=0x240;
    param[DT_FX+6]=0x580;
    param[DT_FX+8]=0x118;
    module_set_param(PARAM_TUNE, 65536);
    module_set_param(PARAM_FREQ, 220*65536);
    module_set_param(PARAM_AMP_LEVEL, 0x7fffffff);
    module_set_param(PARAM_RES, 0x40000000);
}

void module_process(fract32 *in, fract32 *out) {
    uint32_t p = phase, preset = (uint32_t)param[PARAM_OSC_TYPE];
    int32_t gain = ((param[PARAM_AMP] >> 16)*(param[PARAM_AMP_LEVEL] >> 16))>>15;
    int32_t left,right,mix=0;
    if(cap && cap<=8)capture_sample(in);
    if(gain){
        int32_t *op=&param[DT_OP];
        unsigned ratio=1u+((preset>>1)&3u)+(op[2]>>5);
        int32_t depth=17408;
        uint32_t dp=(1u+(op[6]>>5))*p;
        int32_t d;
        if(param[DT_BUS+5])dp+=(uint32_t)(sine_q15(dp*2u)*param[DT_BUS+5]*96);
        d=(sine_q15(dp)*op[7])>>8;
        int32_t c=(sine_q15((1u+(op[4]>>5))*p+(uint32_t)(d*depth))*op[5])>>8;
        int32_t b=(sine_q15(ratio*p+((preset&1u)?(uint32_t)(c*depth):0u))*op[3])>>8;
        int32_t a=(sine_q15((1u+(op[0]>>5))*p+(uint32_t)(b*depth))*op[1])>>8;
        mix=(preset&1u)?a:(a+c)>>1;
    }
    phase += increment;
    v51_mix();
    left=right=beat(live_filter((mix*gain)>>15));
    left-=side50;right+=side50;
    if(in && param[DT_INPUT]){
        unsigned i;
        for(i=0;i<2;i++){
            unsigned linked=param[DT_INPUT]==1;
            unsigned strip=linked?0:i;
            int32_t x=lane(5+i,in[i]>>16);
            int32_t pan=linked?(i?256:0):param[DT_PAN+i];
            if(!linked && pan==255)pan=256;
            x=(x*param[DT_GAIN+strip])>>8;
            left+=(x*(256-pan))>>8;
            right+=(x*pan)>>8;
        }
    }
    if(run96||queued96()){int x=next96()/2;left+=x;right+=x;}
    perform64(&left,&right);
    v51_limit(&left,&right);
    out[0]=left*16384;
    out[1]=right*16384;
    if(cap>8)capture_sample(out);
}

int32_t module_get_param(uint16_t i) {
    if(i==0x3a00)return 256-queued96();
    if(i==0x3a01)return gaps96;
    if(i==0x3a02)return rejected96;
#ifdef __bfin__
    // Read only BF527 EBIU controller registers. No external RAM access.
    if(i==0x3124)return *(volatile uint16_t*)0xffc00a14u;
    if(i==0x3125)return *(volatile uint32_t*)0xffc00a10u;
    if(i==0x3126)return *(volatile uint16_t*)0xffc00a1cu;
#endif
    if(i>=0x3130&&i<0x3134){
        unsigned slot=i-0x3130;
        if(cap||param[DT_RUN])return -1;
        if(!(loaded&(1u<<slot)))return 0;
        return (length72[slot]?length72[slot]:4096)|(speed71[slot]<<13);
    }
    if(i>=0x5000&&i<0x6000){
        const uint8_t *p=(const uint8_t*)pool.pcm[(i-0x5000)>>10]+4*(i&1023);
        return (int32_t)(p[0]|((unsigned)p[1]<<8)|((unsigned)p[2]<<16)|((unsigned)p[3]<<24));
    }
    if(i==0x3104)return loaded;
    if(i==DT_IO_CMD)return io_status;
    if(i==V51_PEAK){int32_t r=(int32_t)(peak51|((clips51>65535?65535:clips51)<<16));peak51=clips51=0;return r;}
    if(io_status==1 && i>=DT_IO_DATA && i<DT_IO_DATA+DT_BYTES/2)
        return get16(2*(i-DT_IO_DATA));
    return i<PARAM_COUNT ? param[i] : 0; }
uint32_t module_get_param_count(void) { return PARAM_COUNT; }
void module_get_param_name(uint16_t i, char *text) {
    (void)i;
    copy_string(text, "Digitribe", MAX_PARAM_NAME_LENGTH);
}
