#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "monosynth.c"
int main(void){
 for(unsigned k=0;k<4;k++)for(unsigned rev=0;rev<=1;rev++){
  module_init(); param[DT_RUN]=0;
  unsigned meta=4096|((4+k)<<13);
  module_set_param(0x312a,meta<<2);
  for(unsigned j=0;j<2048;j++)module_set_param(0x3200+j,0xf0f0);
  assert(module_get_param(0x3130)==meta);
  assert(read95(0,0)==-128&&read95(0,8191)==127);
  v51_param((P_ENGINE<<8)|E_SAMPLE);
  cfg63[0][0]=32;pp51[0][P_SHAPE]=0;trim65[0]=rev<<20;
  v51_hit((60<<4)|(100<<11)|(1<<23));
  assert(windows65[0].hi==(8192u<<16));
  assert(v51[0].pos==(rev?8191u<<16:0));
  int32_t in[2]={0},out[2];
  unsigned n=0;
  while(v51_active&&n<300000){module_process(in,out);n++;}
  printf("rate %u reverse %u frames %u\n",k,rev,n);
  assert(n>(32000u<<k)&&n<(34000u<<k));
 }
 module_init();cap51=16;
 for(unsigned p=0;p<16;p++){
  v51_param((p<<12)|(P_ENGINE<<8)|E_BASS);
  cfg63[p][0]=0;pp51[p][P_IFXON]=1;pp51[p][P_IFX]=0;
  v51_hit(p|(60<<4)|(100<<11));
  assert(load92()==jobs63);
 }
 assert(v51_active==65535);
 puts("Packed playback and bypassed insert budget PASS");
}
