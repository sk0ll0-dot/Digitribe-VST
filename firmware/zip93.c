#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "monosynth.c"
static void hit(unsigned p,unsigned note){v51_hit(p|(note<<4)|(100<<11)|(12<<18));}
static void run(int blocks){int32_t in[2]={0},y[2];for(int j=0;j<blocks*V51_BLOCK;j++)module_process(in,y);}
int main(){
 module_init();
 v51_param((P_ENGINE<<8)|E_LEAD);cfg63[0][0]=0;
 v51_param((P_LEVEL<<8)|20);v51_param((P_TONE<<8)|30);
 hit(0,60);
 int v=-1;for(int i=0;i<16;i++)if(v51_active&(1u<<i))v=i;
 assert(v>=0);
 assert(v51[v].sm[0]==20&&v51[v].sm[1]==30);       /* note start: snaps */
 run(1);assert(v51[v].sm[0]==20);
 v51_param((P_LEVEL<<8)|255);v51_param((P_TONE<<8)|0);
 int last=20,blocks=0;
 while(v51[v].sm[0]!=255){run(1);blocks++;assert(v51[v].sm[0]>last);
   assert(v51[v].sm[0]-last<=31);last=v51[v].sm[0];assert(blocks<100);}
 printf("level 20->255 glides in %d blocks (%.1f ms), max step <=31\n",blocks,blocks/3.0);
 assert(blocks>=8);
 while(v51[v].sm[1]){run(1);}
 v51_param((P_LEVEL<<8)|40);hit(0,62);
 v=-1;for(int i=0;i<16;i++)if((v51_active&(1u<<i))&&v51[i].note==62)v=i;
 assert(v>=0&&v51[v].sm[0]==40);                     /* new note: snaps, step locks stay sharp */
 puts("Knob glide and note snap PASS");
}
