// 93 trig conditions on the real groove.c/native.c (host). Simulation evidence only.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "cpu/native.c"
U _bank_begin[1],_bank_end[1];
void trace76(unsigned a,unsigned b,unsigned c){}
void ft_set_module_param(unsigned short a,unsigned short b,int c){}
unsigned systick_get(void){return 0;}
void note67(U a,U b,U c,U d){}
void tick67(void){}
static void clean(void){
 for(int b=0;b<8;b++){Pattern*p=&song.pat[b];p->length=16;
  for(int t=0;t<16;t++){p->p[t].len=16;p->p[t].reserved=0;p->p[t].mute=0;for(int k=0;k<128;k++){p->p[t].s[k].on=0;p->p[t].s[k].cond=0;p->p[t].s[k].prob=100;}}}
}
static Step*st(int b,int t,int k,int cond){Step*s=&song.pat[b].p[t].s[k];s->on=1;s->cond=cond;return s;}
// Which passes of pattern 0 (16 steps) the step (t,k) fired on, as a bit mask.
static U fired(int t,int k,int passes){
 U m=0;start();
 for(int j=0;j<passes*16*24;j++){unsigned n=tick();for(unsigned i=0;i<n;i++)if(events[i].part==t&&events[i].step==k&&events[i].type==1&&events[i].rat==0)m|=1u<<(j/384);}
 stop();return m;
}
static int code(int a,int b){return 11+b*(b-1)/2-1+a-1;}
int main(){
 init();modeSet(0);clean();
 // A:B, all 35
 for(int b=2;b<=8;b++)for(int a=1;a<=b;a++){
  clean();st(0,0,0,code(a,b));U m=fired(0,0,24),want=0;
  for(int l=0;l<24;l++)if(l%b==a-1)want|=1u<<l;
  assert(m==want);
 }
 assert(code(8,8)==45);
 clean();st(0,0,0,7);assert(fired(0,0,6)==1);              // 1ST
 clean();st(0,0,0,8);assert(fired(0,0,6)==0x3e);           // !1ST
 clean();st(0,0,0,1);fillOn=0;assert(fired(0,0,4)==0);fillOn=1;assert(fired(0,0,4)==15);
 clean();st(0,0,0,2);assert(fired(0,0,4)==0);fillOn=0;assert(fired(0,0,4)==15);
 // PRE / !PRE follow the last conditional step of the same part; NEI / !NEI the part before.
 clean();st(0,0,0,code(1,2));st(0,0,4,3);st(0,0,8,4);st(0,1,4,5);st(0,1,8,6);st(0,1,12,code(2,3));st(0,2,6,5);
 start();U pre=0,npre=0,nei=0,nnei=0,nei2=0;
 for(int j=0;j<8*384;j++){unsigned n=tick();for(unsigned i=0;i<n;i++){Event*e=&events[i];if(e->type!=1)continue;U L=1u<<(j/384);
  if(e->part==0&&e->step==4)pre|=L;if(e->part==0&&e->step==8)npre|=L;
  if(e->part==1&&e->step==4)nei|=L;if(e->part==1&&e->step==8)nnei|=L;if(e->part==2&&e->step==6)nei2|=L;}}
 stop();
 assert(pre==0x55&&npre==0xaa);
 assert(nei==0x55&&nnei==0xaa);
 // part 2 NEI looks at part 1: its 2:3 step at 12 (passes 1,4,7) sets the state for the next pass (2,5)
 assert(nei2==0x24);
 // LAST in a chain: pattern 0 then 1; part 0 has 4 steps -> 4 laps per pass, only the last lap plays
 clean();modeSet(2);song.nchain=2;song.chain[0]=0;song.chain[1]=1;
 song.pat[0].p[0].len=4;st(0,0,0,9);st(0,0,1,10);
 start();U last=0,nlast=0;
 for(int j=0;j<384;j++){unsigned n=tick();for(unsigned i=0;i<n;i++){Event*e=&events[i];if(e->type!=1||e->part)continue;
  if(e->step==0)last|=1u<<(j/96);if(e->step==1)nlast|=1u<<(j/96);}}
 stop();assert(last==15&&nlast==0);   // the whole last pass before the chain moves on
 // No chain: LAST never plays, !LAST always
 song.nchain=0;modeSet(0);assert(fired(0,1,2)==3);assert(fired(0,0,2)==0);
 // Queued pattern: LAST plays in the bar before the switch
 clean();modeSet(0);song.pat[0].p[0].len=4;st(0,0,0,9);start();U q=0;
 for(int j=0;j<4*384;j++){if(j==2*384+10)launch(1);unsigned n=tick();for(unsigned i=0;i<n;i++)if(events[i].type==1&&events[i].part==0&&events[i].step==0&&song.active==0)q|=1u<<(j/96);}
 stop();assert(q==0xe00);   // quarters 9-11: after the queue, before the bar line
 // PCM choice and condition share the byte; both survive
 clean();launch(0);native_select(3);Step*s=st(0,3,5,code(3,4));
 assert(sample73(5,1)==1&&sample73(5,1)==2&&s->cond%48==code(3,4)&&s->cond/48==2);
 // Probability on top of a condition; chance off keeps the condition
 s->cond=code(1,2);s->prob=5;U pm=fired(3,5,8);assert((pm&0xaa)==0);
 native_chance_toggle();assert(fired(3,5,8)==0x55);native_chance_toggle();
 // Validation
 s->cond=46;assert(!patternOK(cur()));s->cond=240;assert(!patternOK(cur()));s->cond=4*48+45;assert(patternOK(cur()));
 // Save is v4; an older v3 file is upgraded on load (1ST, !1ST, FILL, !FILL, every 2..8 laps, PCM kept)
 clean();launch(0);U n=encode(1,5);assert(n&&buffer()[5]==4);
 static const B old[12]={0,1,2,3,4,5,6,7,8,9,10,11},want[12]={0,7,8,1,2,11,13,16,20,25,31,38};
 Pattern*f=(Pattern*)(buffer()+512);
 for(int i=0;i<12;i++)f->p[0].s[i].cond=old[i]|((i%5)<<4);
 buffer()[5]=3;wr(buffer()+16,crc(buffer()+512,sizeof(Pattern)));wr(buffer()+508,crc(buffer(),508));
 assert(valid(n,1)&&buffer()[5]==4);
 for(int i=0;i<12;i++)assert(f->p[0].s[i].cond==want[i]+(i%5)*48);
 assert(load(n,1));
 // a v2 file may not carry PCM choices; a v3 file with an unknown old code is refused
 n=encode(1,6);f=(Pattern*)(buffer()+512);f->p[0].s[0].cond=12;buffer()[5]=3;
 wr(buffer()+16,crc(buffer()+512,sizeof(Pattern)));wr(buffer()+508,crc(buffer(),508));assert(!valid(n,1));
 // Ratchets: a !PRE step with chance 99 and 4 ratchets plays all 4 (PRE/NEI never write the state)
 clean();modeSet(0);Step*r4=st(0,0,0,4);r4->prob=99;r4->rat=4;start();U subs=0;
 for(int j=0;j<384;j++){unsigned n=tick();for(unsigned i=0;i<n;i++)if(events[i].type==1&&events[i].part==0)subs|=1u<<events[i].rat;}
 stop();assert(subs==15);r4->rat=1;
 // A muted part still evaluates: NEI on part 2 follows muted part 1
 clean();st(0,0,0,code(1,2));song.pat[0].p[0].mute=1;st(0,1,4,5);assert(fired(1,4,6)==0x15);assert(fired(0,0,6)==0);
 puts("PASS 93 trig conditions: 35 A:B, 1ST/!1ST, FILL/!FILL, PRE/!PRE, NEI/!NEI, LAST/!LAST (chain, none, queue), ratchets, muted neighbour,");
 puts("     PCM choice kept, probability on top, chance off keeps conditions, validation, v3 files upgraded to v4");
}
