#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include "monosynth.c"
// Host replay uses a deliberately narrow set of events.
void start96(void){module_init();}
void part96(int p,int engine,int level,int pan){
 module_set_param(V51_PARAM,(p<<12)|(P_ENGINE<<8)|engine);
 module_set_param(V51_PARAM,(p<<12)|(P_LEVEL<<8)|level);
 module_set_param(V51_PARAM,(p<<12)|(P_PAN<<8)|pan);
}
void hit96(int p,int note,int velocity,int gate){
 module_set_param(V51_HIT,p|(note<<4)|(velocity<<11)|(gate<<18));
}
int feed96(const int16_t *src,int n,int last){
 if(n<0||n>256||queued96()+n>256||end96)return 0;
 for(int i=0;i<n;i++)if(!push96(src[i]))return 0;
 end96=last;return 1;
}
int free96(void){return 256-queued96();}
int misses96(void){return gaps96;}
void render96(int16_t *pcm,int count){
 int32_t in[2]={0},out[2];
 for(int i=0;i<count;i++){
  module_process(in,out);
  *pcm++=out[0]>>16;*pcm++=out[1]>>16;
 }
}
#ifdef TEST96
int main(void){
 module_set_param(0x3a00,0);
 for(int j=0;j<128;j++)module_set_param(0x3a01,0x0002ffff);
 assert(module_get_param(0x3a00)==0);module_set_param(0x3a01,1);assert(module_get_param(0x3a02)==1);
 assert(next96()==-1);for(int j=0;j<3;j++)next96();assert(next96()==2);
 reset96();
 for(int i=0;i<256;i++)assert(push96(i));
 assert(!push96(99));
 for(int i=0;i<256;i++)for(int j=0;j<4;j++){int x=next96();if(!j)assert(x==i);}
 assert(!next96()&&gaps96==1);
 for(int i=0;i<191;i++)assert(push96(100));
 assert(!next96());end96=1;assert(next96()==100);
 reset96();wr96=rd96=0xffffff80u;
 for(int i=0;i<1200000;i++){
  assert(push96(i));if(i<191)continue;
  assert(next96()==(int16_t)(i-191));for(int j=0;j<3;j++)next96();
 }
 assert(!gaps96);
 puts("FIFO wrap, overflow, starvation, restart, EOF and 100 seconds PASS");
}
#endif
void trigger96(int value){module_set_param(V51_HIT,value);}
void param96(int value){module_set_param(V51_PARAM,value);}
void config96(int value){module_set_param(0x3122,value);}
void tempo96(int bpm){module_set_param(DT_BPM,bpm);}
