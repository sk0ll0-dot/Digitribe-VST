// One analyser shared by the mutually exclusive capture and PCM upload paths.
// Locate a rise in short-term level near each sixteenth, in a single pass.
static uint16_t onset73[4][16];
static unsigned level73,energy73,score73,bin73;
static void analyse73(unsigned slot,unsigned pos,int sample,unsigned length){
    unsigned bin,delta,rise;
    if(!pos){
        unsigned i;
        for(i=0;i<16;i++)onset73[slot][i]=0;
        level73=energy73=score73=bin73=0;
    }
    if(pos>=length||length<256)return;
    energy73+=sample<0?-sample:sample;
    if((pos&7)!=7)return;
    rise=energy73>level73?energy73-level73:0;
    level73=(level73*3+energy73)>>2;
    energy73=0;
    pos-=7;
    bin=bin73;
    if(pos*32>=(2*bin+1)*length){bin73=++bin;score73=0;}
    if(!bin||bin>=16)return;
    delta=pos*16>bin*length?pos*16-bin*length:bin*length-pos*16;
    if(delta*8<=3*length && rise>score73 && rise>48+level73/2){
        score73=rise;onset73[slot][bin]=pos;
    }
}
static unsigned snap73(unsigned slot,unsigned edge,unsigned width,unsigned total){
    unsigned i;
    if(!edge||edge>=total||width<16)return edge;
    for(i=1;i<16;i++){
        unsigned hit=onset73[slot][i];
        if(hit && (hit>edge?hit-edge:edge-hit)*8<=width*3)return hit;
    }
    return edge;
}
