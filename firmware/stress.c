#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "monosynth.c"
int main(){
 module_init();
 loaded=15;cap51=8;
 for(unsigned p=0;p<5;p++){
 v51_param((p<<12)|(P_ENGINE<<8)|E_SAMPLE);
 cfg63[p][0]=32;length72[p&3]=64;pp51[p][P_SHAPE]=0;
 v51_hit(p|(60<<4)|(100<<11)|(1<<23));
 }
 int32_t in[2]={0},out[2];
 for(int i=0;i<4096;i++)module_process(in,out);
 printf("Active after short samples finished: %u\n",__builtin_popcount(v51_active));
 assert(!v51_active);
 trim65[0]=1u<<21;
 v51_hit((60<<4)|(100<<11)|(1<<23));
 for(int i=0;i<4096;i++)module_process(in,out);
 assert(v51_active);
 param[DT_RUN]=0;
 for(unsigned k=0;k<4;k++){
  module_set_param(0x3128,(k<<8)+1);
  assert(cap==1&&shift71==k);
  module_set_param(0x3104,1);
  assert(cap==1&&!upload_slot);
  int32_t audio[2]={1<<29,0};
  for(unsigned n=0;n<(16384u<<k);n++)capture_sample(audio);
  assert(!cap && length72[0]==4096&&speed71[0]==k && pool.pcm[0][4095]==32);
  module_set_param(0x312a,(4096|(k<<13))<<2);
  module_set_param(0x3102,1);
  assert(upload_slot==1&&!cap);
  for(unsigned j=0;j<2048;j++)module_set_param(0x3200+j,0x2020);
  assert(!upload_slot&&speed71[0]==k&&(loaded&1));
 }
 for(unsigned k=0;k<4;k++)for(int polarity=0;polarity<2;polarity++){
  module_set_param(0x3128,(k<<8)+1);
  int32_t audio[2]={polarity?INT32_MAX:INT32_MIN,0};
  for(unsigned n=0;n<(16384u<<k);n++)capture_sample(audio);
  assert(pool.pcm[0][4095]==(polarity?127:-128));
 }
 puts("Loop, capture rates, DSP reload and capture/upload exclusion PASS");
}
