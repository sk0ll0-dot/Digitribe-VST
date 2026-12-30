#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "monosynth.c"
static void hit(unsigned p,unsigned note){v51_hit(p|(note<<4)|(100<<11)|(12<<18));}
int main(){
 module_init();
 for(unsigned i=0;i<16;i++){v51_param((i<<12)|(P_ENGINE<<8)|E_LEAD);cfg63[i][0]=0;pp51[i][P_IFXON]=0;}
 cap51=8;
 for(unsigned i=0;i<8;i++)hit(i,60);
 assert(v51_active==255);
 for(unsigned i=0;i<8;i++)assert(owner63[i]==i);
 cap51=16;
 for(unsigned i=8;i<16;i++)hit(i,60);
 assert(jobs63==16);cap51=8;schedule63(16);assert(v51_active==65535);
 v51_param((P_IFX<<8)|23);v51_param((P_IFXON<<8)|1);
 assert(pending92&1);assert(v51_active==65535);
 v51_active&=~(1u<<15);hit(0,60);
 assert(!(pending92&1)&&pp51[0][P_IFX]==23&&jobs63==16);
 int32_t in[2]={0},y[2];for(int j=0;j<128;j++)module_process(in,y);
 module_init();cap51=16;
 for(unsigned i=0;i<16;i++){v51_param((i<<12)|(P_ENGINE<<8)|E_KICK);hit(i,60);assert(jobs63<=16);}
 assert(__builtin_popcount(v51_active)==8&&load92()<=16);
 {unsigned seen=0;for(unsigned i=0;i<16;i++)if(v51_active&(1u<<i))seen|=1u<<owner63[i];assert(seen==0xff00);}
 module_init();v51_param((P_ENGINE<<8)|E_LEAD);cfg63[0][0]=3;
 for(int k=0;k<5;k++)hit(0,60+k);
 assert(__builtin_popcount(v51_active)==4);
 assert(v51[0].note==64);for(int i=1;i<4;i++)assert(v51[i].note==60+i);
 module_init();
 for(unsigned i=0;i<16;i++){v51_param((i<<12)|(P_ENGINE<<8)|E_LEAD);cfg63[i][0]=0;pp51[i][P_IFXON]=0;}
 for(unsigned i=0;i<12;i++)hit(i,60);
 module_deadlines(3);assert(!module_guard());param[DT_RUN]=1;
 module_deadlines(2);assert(!module_guard());module_deadlines(1);
 assert(module_guard()&&budget94==12);hit(12,60);assert(v51_active==4095&&owner63[0]==12);
 for(int j=0;j<256;j++)space_fx(0,0,0);assert(!guard_mix);
 module_deadlines(1);assert(budget94==12&&v51_active==4095);
 for(int j=0;j<47;j++)module_deadlines(0);assert(budget94==12);
 module_deadlines(0);assert(budget94==16);
 module_deadlines(1);
 for(int j=0;j<96;j++)module_deadlines(0);
 assert(!module_guard()&&budget94==16);
 for(int j=0;j<256;j++)space_fx(0,0,0);assert(guard_mix==256);
 hit(0,60);assert(v51_active==8191);puts("Adaptive load and recovery PASS");
 puts("cap, full schedule and competing attacks PASS");
}
