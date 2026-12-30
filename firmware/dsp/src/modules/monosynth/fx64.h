// Fixed-point effects. Keep the four short delay lines exclusive to one voice each.
static int8_t taps64[4][512];
static uint8_t tapOwner64[4];
static unsigned tapValid64[4];
static int8_t hist64[2048];
static unsigned type64,x64,y64,period64,write64,loop64,clock64,rand64=9876543,valid64;
static int32_t lp64,bp64;
static unsigned inc64,frac64;
static void init64(void){
    unsigned i;
    for(i=0;i<4;i++){tapOwner64[i]=255;tapValid64[i]=0;}
    type64=valid64=write64=clock64=0;lp64=bp64=0;
}
static void master64(unsigned v){
    unsigned mode=(v>>16)&31,bpm=(unsigned)param[DT_BPM];
    if(mode>16)mode=0;
    if(bpm<40||bpm>300)bpm=120;
    if(type64!=mode){clock64=0;loop64=frac64=0;lp64=bp64=0;}
    x64=v&255;y64=(v>>8)&255;type64=mode;
    period64=(mode==5?45000u:mode==6?60000u:90000u)/bpm;
    if(period64>2047)period64=2047;
    inc64=0x20000000u/period64;
}
// Capture a 6 kHz circular mono history. Freeze modes read only previously filled positions.
__attribute__((noinline)) static void perform64(int32_t *l,int32_t *r){
    int32_t x=clamp16((*l+*r)>>1),w=x,a=(int)x64,m=(int)y64;
    unsigned t=type64,i=clock64++,len=period64;
    if(!t||t<4||t>10){
        if(!(i&7)){hist64[write64]=(int8_t)(x>>8);write64=(write64+1)&2047;if(valid64<2048)valid64++;}
    }
    if(!t||!m||(bypass50&16))return;
    if(t<=3){
        int f=40+((a*a*3)>>3),h;
        lp64=clamp16(lp64+((bp64*f)>>15));h=clamp16(x-lp64-((bp64*(26000-90*m))>>14));
        bp64=clamp16(bp64+((h*f)>>15));w=t==1?lp64:t==2?h:bp64;
    }else if(t<=10){
        unsigned behind;
        if(t==9)len=8+(x64<<1);
        if(t==10)len=32+(x64<<2);
        if(t==7||t==8){
            unsigned rate=t==7?(i>32767?0:256-(i>>7)):256;
            frac64+=(rate*(256-x64))>>8;
        }else frac64+=256;
        if(frac64>=2048){frac64-=2048;loop64++;}
        if(loop64>=len)loop64=0;
        behind=len-loop64;
        if(t>=4&&t<=6){unsigned offset=(x64*len)>>8;behind=behind>offset?behind-offset:behind+len-offset;}
        if(behind>valid64)return;
        w=(int)hist64[(write64-behind)&2047]*256;
    }else if(t==11){unsigned shift=1+(x64>>4);if(shift>14)shift=14;w=(x>>shift)*(1<<shift);}
    else if(t==12||t==13){
        unsigned delay=t==12?33+(x64<<1):32+7*x64;
        if(valid64>=delay){
            int z=(int)hist64[(write64-delay)&2047]*256;
            if(t==12)z=(z+(int)hist64[(write64-(delay>>1))&2047]*256+(int)hist64[(write64-23)&2047]*256)/3;
            w=clamp16(x+z);
            if(!(i&7))hist64[(write64-1)&2047]=(int8_t)(clamp16(x+((z*m)>>9))>>8);
        }
    }else if(t==14){frac64+=inc64;w=(x*(int)(frac64>>24))>>8;}
    else if(t==15){rand64=rand64*1664525u+1013904223u;lp64+=((((int32_t)rand64>>16)-lp64)*(a+1))>>8;w=clamp16(x+(lp64>>1));}
    else if(t==16)w=(x*sine_q15(i*(uint32_t)(100000+a*550000)))>>15;
    if(t==14)m=(m*(a+1))>>8;
    *l=clamp16(*l+(((w-*l)*m)>>8));*r=clamp16(*r+(((w-*r)*m)>>8));
}
__attribute__((noinline)) static int32_t insert64(Voice51 *s,int32_t x,unsigned t,int m){
    int32_t w=x,mag=x<0?-x:x;
    s->fxphase+=30000u+(unsigned)m*800u;
    if(t<=11){
        int c=120+((sine_q15(s->fxphase)>>9)*m>>7),h,f;
        if(c<8)c=8;if(c>240)c=240;f=c*c*3>>3;
        s->fxlo=clamp16(s->fxlo+((s->fxbp*f)>>15));h=clamp16(x-s->fxlo-((s->fxbp*(24000-m*80))>>14));
        s->fxbp=clamp16(s->fxbp+((h*f)>>15));
        w=t==8?s->fxlo:t==9?h:t==10?s->fxbp:clamp16(h+s->fxlo);
    }else if(t==12||t==17){
        s->fxenv+=(mag-s->fxenv)>>(mag>s->fxenv?4:9);
        if(t==12){int gain=32767-(s->fxenv>6000?s->fxenv-6000:0);w=(x*gain)>>15;}
        else w=clamp16(x+((x*(mag-s->fxenv))>>14));
    }else if(t==13)w=(x*sine_q15(s->fxphase*190u))>>15;
    else if(t==14){if(!s->fxcount){s->fxhold=x;s->fxcount=1+(m>>3);}s->fxcount--;w=s->fxhold;}
    else if(t==15||t==16){s->fxlo+=(x-s->fxlo)>>5;w=clamp16(x+(t==15?s->fxlo:x-s->fxlo));}
    else if(t==18)w=v51_curve(x*3+3000)-v51_curve(3000);
    else if(t==19)w=clamp16(x*12);
    else if(t==20)w=clamp16(mag*3-24000);
    else if(t==23){
        int f=24000+((sine_q15(s->fxphase)*7000)>>15);
        w=clamp16(s->fxhold-((x*f)>>15));s->fxhold=clamp16(x+((w*f)>>15));int z=clamp16(s->fxbp-((w*f)>>15));
        s->fxbp=clamp16(w+((z*f)>>15));w=(z+x)>>1;
    }else if(t==21||t==22){
        unsigned k=s->tap;
        if(k<4&&tapOwner64[k]==s->slot){
            int lfo=sine_q15(s->fxphase);
            unsigned delay=40*1024+lfo;
            unsigned lag=t==21?310+(lfo>>8):delay>>10;
            unsigned pos=s->count&511;
            int z=tapValid64[k]>=lag?(int)taps64[k][(pos-lag)&511]*256:0;
            if(t==22){
                int prev=tapValid64[k]>lag?(int)taps64[k][(pos-lag-1)&511]*256:0;
                z+=((prev-z)*(int)(delay&1023))>>10;
            }
            taps64[k][pos]=(int8_t)(clamp16(x+(t==22?z>>1:0))>>8);
            if(tapValid64[k]<512)tapValid64[k]++;
            w=clamp16(x+z);
        }
    }
    return clamp16(x+(((w-x)*m)>>8));
}
static void alloc64(Voice51 *s,unsigned type){
    unsigned i;s->tap=4;
    for(i=0;i<4;i++)if(tapOwner64[i]==s->slot)tapOwner64[i]=255;
    if(type!=21&&type!=22)return;
    for(i=0;i<4;i++)if(tapOwner64[i]>=16||!(v51_active&(1u<<tapOwner64[i]))){
        tapOwner64[i]=s->slot;tapValid64[i]=0;s->tap=i;return;
    }
}
