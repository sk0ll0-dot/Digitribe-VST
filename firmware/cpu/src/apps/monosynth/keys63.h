// Build 63. Keep project extension within bytes 388..459 of the existing CRC-protected header.
static uint8_t synth63[16][4] __attribute__((section(".dtbank")));
static unsigned trim65[16] __attribute__((section(".dtbank")));
static void send65(unsigned p){ft_set_module_param(0,0x3127,(trim65[p]<<4)|p);}
static unsigned source65,threshold65;
static unsigned pending63,scale63,root63,chord63;
static const char *const filters63[]={"Off","LP 12","HP 12","BP 12","LP 24","HP 24","BP 24"};
static const char *const scales63[]={"Chromatic","Major","Minor","Phrygian","Harm minor","Dorian","Pentatonic"};
static const char *const roots63[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
static const char *const chords63[]={"Single","Triad","Seventh"};
static void send63(unsigned p,unsigned k){
    ft_set_module_param(0,0x3122,(p<<12)|(k<<8)|synth63[p][k]);
}
static void restore63(const uint8_t *h){
    unsigned i;
    if(h && memcmp(h+388,"EG63",4))h=0;
    for(i=0;i<16;i++){
        uint8_t *c=synth63[i];trim65[i]=0;if(h)memcpy(trim65+i,h+460+i*3,3);
        if(h){memcpy(c,h+392+4*i,4);c[0]&=63;if((c[0]&28)==28)c[0]&=~28;}
        else {c[0]=0;c[1]=160;c[2]=80;c[3]=128;}
    }
    scale63=h&&h[456]<7?h[456]:0;
    root63=h&&h[457]<12?h[457]:0;
    chord63=h&&h[458]<3?h[458]:0;
    off64();effect64=h&&h[459]<=16?h[459]:0;xy_hold=0;
    if(effect64)xy_mode=5;else if(xy_mode==5)xy_mode=1;
    pending63=80;
}
static void store63(uint8_t *h){
    unsigned i;for(i=0;i<16;i++)memcpy(h+460+i*3,trim65+i,3);
    memcpy(h+388,"EG63",4);memcpy(h+392,synth63,64);
    h[456]=scale63;h[457]=root63;h[458]=chord63;h[459]=effect64;
}
static unsigned melodic63(unsigned p){
    unsigned e=pp[p][P_ENGINE];
    return e==E_BASS||e==E_LEAD||e==E_PLUCK||e==E_STAB||e==E_HOOVER;
}
static unsigned pitch63(unsigned degree){
    static const uint8_t intervals[7][7]={{0},{0,2,4,5,7,9,11},{0,2,3,5,7,8,10},
       {0,1,3,5,7,8,10},{0,2,3,5,7,8,11},{0,2,3,5,7,9,10},{0,3,5,7,10}};
    unsigned n=scale63==6?5:7;
    return octave*12+root63+(scale63?(degree/n)*12+intervals[scale63][degree%n]:degree);
}
typedef struct { uint8_t part,n,notes[4]; } Held63;
static Held63 held63[16] __attribute__((section(".dtbank")));
static void release63(unsigned pad){
    Held63 *h=held63+pad;
    while(h->n){
        unsigned i,j,n=h->notes[--h->n],shared=0;
        for(i=0;i<16;i++)if(i!=pad&&held63[i].part==h->part)
            for(j=0;j<held63[i].n;j++)if(held63[i].notes[j]==n)shared=1;
        if(!shared)ft_set_module_param(0,V51_HIT,h->part|(n<<4));
    }
}
static void play63(unsigned degree,unsigned vel,unsigned pad){
    static const uint8_t major[]={0,4,7,11};
    unsigned i,n=chord63?chord63+2:1,poly=melodic63(sel)?(synth63[sel][0]&3)+1:1;
    unsigned hold=pad<16 && (synth63[sel][0]&32);
    if(n>poly)n=poly;
    if(!vel)vel=100;
    if(vel>127)vel=127;
    for(i=0;i<n;i++){
        unsigned note=pitch63(degree+(scale63?2*i:major[i]));
        if(pp[sel][P_ENGINE]==E_SAMPLE && (trim65[sel]&(3<<18)))note=48+(degree&15);
        if(note>127)break;
        if(hold){
            Held63 *h=&held63[pad];h->part=sel;h->notes[h->n++]=note;
        }
        ft_set_module_param(0,V51_HIT,sel|(note<<4)|(vel<<11)|(6u<<18)|(hold?1u<<23:0));
    }
    native_flash[sel]=80;
}
