#include <assert.h>
#include <stdio.h>
#include "cpu/native.c"
U _bank_begin[1],_bank_end[1];
void trace76(unsigned a,unsigned b,unsigned c){}
void ft_set_module_param(unsigned short a,unsigned short b,int c){}
unsigned systick_get(void){return 0;}
void note67(U a,U b,U c,U d){}
void tick67(void){}
int main(){
 init();modeSet(1);
 for(int b=0;b<8;b++){
 launch(b);cur()->length=128;
 for(int p=0;p<16;p++){
 native_select(p);native_erase(p);native_length(1);
 for(unsigned k=0;k<128;k++){
 native_set_page(k/16);assert(native_page()==k/16);
 assert(native_pad(k%16,0,0)==(0x500|k));
 native_set_note(k,36+k%60);assert(native_step_note(p,k)==36+k%60);
 }
 assert(native_len(p)==128);
 }
 }
 sceneSet(0,0,0);sceneSet(9,1,8);sceneLaunch(0);start();
 for(int j=0;j<3072;j++){
 if(j==3)sceneLaunch(9);
 unsigned n=tick();assert(song.active==0);
 if(!(j%24)){assert(n==16);for(int i=0;i<16;i++)assert(events[i].step==j/24);}
 }
 assert(tick()==15&&song.active==1&&muteMask()==8);stop();
 for(int id=0;id<2;id++){
 unsigned n=encode(id,123);assert(n==(id?66:516)*512);
 native_erase(15);assert(load(n,id));assert(native_step_on(15,127));
 buffer()[n-512]^=1;assert(!valid(n,id));
 }
 puts("128 steps x 16 parts x 8 patterns, scene timing and save/load PASS");
}
