#ifndef TRACE76
#define TRACE76(p,c) ((void)0)
#endif
// SPDX-License-Identifier: AGPL-3.0-or-later
// Digitribe Groove. One writer, tick() at 96 PPQN. All persistent fields are bytes.
#include <stdint.h>
typedef uint8_t B;
typedef uint32_t U;
typedef struct {B on,note,vel,micro,prob,rat,cond,gate,lock[4],motion[4];} Step;
typedef struct {B len,mute,sample,base[4],reserved;Step s[128];} Part;
typedef struct {B length,swing,seed,reserved[5];Part p[16];} Pattern;
typedef struct {B tempo,sync,active,nchain,chain[64],channel,fill,mode,dub,reserved[8];Pattern pat[8];} Project;
typedef struct {B part,note,vel,gate,v[4],sample,step,rat,type;} Event;
_Static_assert(sizeof(Step)==16&&sizeof(Part)==2056&&sizeof(Pattern)==32904&&sizeof(Project)==263312,"layout");
static Project song,undoData;
static Pattern *cur(void){return &song.pat[song.active];}
static B waiting=255;
static B canUndo,playing,rec,queue=255,chainAt,replaceFirst,armedPart;
static U elapsed,cycle,total,clockCount;
static B moving66[16];
// 93: trig conditions. Step.cond = PCM choice (0-4) * 48 + condition code (0-45):
// 0 always, 1 FILL, 2 !FILL, 3 PRE, 4 !PRE, 5 NEI, 6 !NEI, 7 1ST, 8 !1ST, 9 LAST, 10 !LAST,
// 11-45 A:B (1:2 2:2 1:3 2:3 3:3 ... 8:8). PRE = last conditional step of this part played,
// NEI = same for the part before it. Probability still applies on top of every condition.
static B lastCond[16],fillOn;   // FILL is live only, never saved
static B knobs[16][4];
static Event events[64];static unsigned ne;
static B blob[512+sizeof(Project)+512];
static void cp(void *to,const void *from,U n){B *a=to;const B *b=from;while(n--)*a++=*b++;}
static void set(void *to,B v,U n){B *a=to;while(n--)*a++=v;}
Project *project(void){return &song;}
B *buffer(void){return blob;}
Event *output(void){return events;}
unsigned count(void){return ne;}
unsigned pos(void){return elapsed/24;}
unsigned ticks(void){return total;}
unsigned clocks(void){return clockCount;}
unsigned running(void){return playing;}
unsigned armed(void){return rec;}
unsigned pending(void){return queue;}
unsigned indexOf(unsigned t){return t<16&&cur()->p[t].len?(cycle*cur()->length+pos())%cur()->p[t].len:0;}
static void base(void){set(moving66,0,16);for(int i=0;i<16;i++)cp(knobs[i],cur()->p[i].base,4);}
void setBase(unsigned t,unsigned p,unsigned v){if(t<16&&p<4&&v<128)cur()->p[t].base[p]=knobs[t][p]=v;}
void stop(void){if(queue<8&&waiting==255)TRACE76(queue,2);waiting=255;playing=rec=ne=0;queue=255;}
static void reset(void){stop();elapsed=cycle=total=clockCount=chainAt=0;set(lastCond,0,16);base();}
void init(void){
 set(&song,0,sizeof song);song.tempo=174;song.mode=3;song.dub=1;canUndo=0;
 for(unsigned b=0;b<8;b++){
  Pattern *p=&song.pat[b];p->length=32;p->seed=b+1;
  for(unsigned t=0;t<16;t++){
   Part *r=&p->p[t];r->len=32;r->base[0]=96;r->base[1]=80;r->base[2]=64;r->base[3]=32;
   for(unsigned k=0;k<128;k++){
    Step *s=&r->s[k];s->note=t<4?36+t:36+(t-4)*2;s->vel=100;s->micro=8;s->prob=100;s->rat=1;s->gate=12;
    set(s->lock,255,4);set(s->motion,255,4);
   }
  }
 }
 reset();
}
void snapshot(void){cp(&undoData,&song,sizeof song);canUndo=1;}
int undo(void){if(!canUndo)return 0;cp(&song,&undoData,sizeof song);reset();canUndo=0;return 1;}
static void activate(B b){song.active=b;elapsed=cycle=0;rec=0;queue=255;set(lastCond,0,16);base();}
#include "performance.h"
void launch(unsigned b){
 if(b>=8)return;
 if(queue<8&&waiting==255)TRACE76(queue,2);
 TRACE76(b,playing?0:1);
 waiting=255;if(!playing)current=255;
 if(playing)queue=b;
 else {activate(b);chainAt=0;}
}
void start(void){reset();waiting=255;if(mode==2&&song.nchain)activate(song.chain[0]);playing=1;}
void clearMotion(unsigned t,unsigned param){
 if(t>=16||param>4)return;
 for(unsigned i=0;i<128;i++){
  B *v=cur()->p[t].s[i].motion;
  if(param==4)set(v,255,4);else v[param]=255;
 }
 base();
}
void arm(unsigned t,unsigned mode,unsigned dub){
 rec=0;
 if(t>=16||mode<1||mode>3)return;
 snapshot();song.mode=mode;song.dub=!!dub;armedPart=t;replaceFirst=!dub;rec=1;
}
static void prepare(void){
 if(!replaceFirst)return;
 Part *r=&cur()->p[armedPart];
 if(song.mode&1)for(int k=0;k<128;k++)r->s[k].on=0;
 if(song.mode&2)clearMotion(armedPart,4);
 replaceFirst=0;
}
int record(unsigned t,unsigned type,unsigned key,unsigned value){
 if(!rec||!playing||t!=armedPart||key>127||value>127||
    (type!=1&&type!=2)||!(song.mode&type)||(type==2&&key>3)||(!value&&type==1))return 0;
 prepare();
 Part *r=&cur()->p[t];
 unsigned j=(elapsed+12)/24, rem=elapsed%24;
 unsigned k=(cycle*cur()->length+j)%r->len;
 Step *s=&r->s[k];
 if(type==1){
  int delta=(int)rem-(rem>=12?24:0)-(j&1?cur()->swing:0);
  s->on=1;s->note=key;s->vel=value;s->micro=delta<-8?0:delta>8?16:delta+8;
 }else{s->motion[key]=value;knobs[t][key]=value;}
 return 1;
}
static U chance_off;
static U hash(U x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);}
static int permit93(Step *s,U t,U lap,U last,U id){
 U c=s->cond%48,ok=1;
 if(c&&c<3)ok=(c==1)==fillOn;
 else if(c&&c<5)ok=(c==3)==lastCond[t];
 else if(c&&c<7)ok=(c==5)==(t?lastCond[t-1]:0);
 else if(c&&c<9)ok=(c==7)==!lap;
 else if(c&&c<11)ok=(c==9)==last;
 else if(c){U a=c-11,b=2;while(a>=b){a-=b;b++;}ok=lap%b==a;}
 ok=ok&&(chance_off||s->prob>hash(id)%100);   // 60: chance off = every step plays
 if((c<3||c>6)&&(c||(!chance_off&&s->prob<100)))lastCond[t]=ok;   // PRE/NEI never change the state
 return ok;
}
static void push(unsigned t,unsigned k,Step *s,unsigned sub,unsigned type){
 if(ne>=64)return;
 Part *r=&cur()->p[t];Event *e=events+ne++;
 e->part=t;e->step=k;e->sample=r->sample;e->note=s->note;e->vel=s->vel;e->type=type;e->rat=sub;
 unsigned max=24/s->rat;e->gate=s->gate<max?s->gate:max;
 for(unsigned i=0;i<4;i++)e->v[i]=type==1&&s->lock[i]!=255?s->lock[i]:knobs[t][i];
 if(type==1){
  U mask=moving66[t];
  for(U i=1;i<4;i++)if(s->lock[i]!=255)mask|=1u<<i;
  if(mask&2){int note=s->note+(int)(e->v[1]*25/128)-12;e->note=note<0?0:note>127?127:note;}
  if(mask&4){U g=1+e->v[2]*24/128;e->gate=g>max?max:g;}
  if(mask&8){U v=s->vel+e->v[3]/2;e->vel=v>127?127:v;}
 }
}
static void advance(void){
 if(waiting<16){recallScene(waiting);return;}
 if(queue<8){current=255;B q=queue;TRACE76(q,1);activate(q);return;}
 if(mode==2&&song.nchain){chainAt=(chainAt+1)%song.nchain;activate(song.chain[chainAt]);return;}
 elapsed=0;cycle++;
}
unsigned tick(void){
 ne=0;if(!playing)return 0;
 if(queue<8 && waiting==255){if(total && total%384==0)advance();else if(elapsed>=cur()->length*24u){elapsed=0;cycle++;}}else if(elapsed>=cur()->length*24u)advance();
 U muted=muteMask();
 Pattern *p=cur();unsigned now=elapsed/24;
 for(unsigned t=0;t<16;t++){
  Part *r=&p->p[t];if(!r->len||r->len>128)continue;
  if(elapsed%24==0){
   Step *s=&r->s[(cycle*p->length+now)%r->len];int changed=0;
   for(unsigned i=0;i<4;i++)if(s->motion[i]!=255){knobs[t][i]=s->motion[i];moving66[t]|=1u<<i;changed=1;}
   if(changed&&!(muted&(1u<<t)))push(t,(cycle*p->length+now)%r->len,s,0,2);
  }
  U mute=muted>>t&1;   // muted parts still evaluate conditions (PRE/NEI), they only stay silent
  // Include adjacent steps for early notes and delayed retriggers. Clip at pattern edges.
  for(unsigned j=now?now-1:0;j<=now+1&&j<p->length;j++){
   unsigned k=(cycle*cur()->length+j)%r->len;Step *s=&r->s[k];if(!s->on||!s->rat||s->rat>8)continue;
   int at=(int)(j*24)+s->micro-8+((j&1)?((r->reserved&15)>0&&(r->reserved&15)<=9?(r->reserved&15)-1:p->swing):0);if(at<0)at=0;
   if(r->reserved>>4){int h=(r->reserved>>4)&15;if(h>8)h=8;at+=(int)(hash(p->seed+t*701u+j*113u+cycle*997u)%(2*h+1))-h;if(at<0)at=0;if(at>=p->length*24)at=p->length*24-1;}
   int d=(int)elapsed-at;if(d<0||d>=24)continue;
   unsigned sub=(d*s->rat+23)/24;
   if(sub>=s->rat||sub*24/s->rat!=(unsigned)d)continue;
   U lap=(cycle*p->length+j)/r->len;
   // LAST: a pattern change is pending (queued: at the bar line; chain or scene: at the end of this pass)
   U last=queue<8||waiting<16||(mode==2&&song.nchain);
   if(permit93(s,t,lap,last,p->seed*65537u+t*4099u+j+cycle*8191u)&&!mute)push(t,k,s,sub,1);
  }
 }
 total++;elapsed++;return ne;
}
// Each F8 corresponds to four ticks. Consumer uses four() offsets at the current clock rate.
static Event batch[256];static B offsets[256];
Event *batchPtr(void){return batch;}B *offsetPtr(void){return offsets;}
unsigned midi(unsigned status){
 if(status==250){start();return 0;}if(status==251){playing=1;return 0;}
 if(status==252){stop();return 0;}if(status!=248||!playing)return 0;
 clockCount++;unsigned n=0;
 for(unsigned d=0;d<4;d++){tick();for(unsigned i=0;i<ne;i++){cp(batch+n,events+i,sizeof(Event));offsets[n++]=d;}}
 return n;
}
static U rd(const B *p){return p[0]|((U)p[1]<<8)|((U)p[2]<<16)|((U)p[3]<<24);}
static void wr(B *p,U x){for(int i=0;i<4;i++){p[i]=x;x>>=8;}}
static U crc(const B *p,U n){
 U x=~0u;while(n--){x^=*p++;for(int i=0;i<8;i++)x=(x>>1)^((0u-(x&1))&0xedb88320u);}
 return ~x;
}
static int patternOK(Pattern *p){
 if(!p->length||p->length>128||p->swing>8)return 0;
 for(unsigned t=0;t<16;t++){
  Part *r=p->p+t;
  if(!r->len||r->len>128||r->mute>1)return 0;
  for(unsigned j=0;j<4;j++)if(r->base[j]>127)return 0;
  for(int k=0;k<128;k++){
   Step *s=r->s+k;
   if(s->on>1||s->note>127||!s->vel||s->vel>127||s->micro>16||s->prob>100||!s->rat||s->rat>8||s->cond>=240||s->cond%48>45||!s->gate||s->gate>24)return 0;
   for(int j=0;j<4;j++)if((s->lock[j]>127&&s->lock[j]!=255)||(s->motion[j]>127&&s->motion[j]!=255))return 0;
  }
 }
 return 1;
}
static int projectOK(Project *p){
 if(p->tempo<40||p->tempo>250||p->active>7||p->nchain>64||p->sync>1||p->channel>15||p->fill>1||p->mode<1||p->mode>3||p->dub>1)return 0;
 for(int k=0;k<64;k++)if(p->chain[k]>7)return 0;
 for(int i=0;i<8;i++)if(!patternOK(&p->pat[i]))return 0;
 return 1;
}
static unsigned version73(const Pattern *p,unsigned count){
 for(unsigned b=0;b<count;b++)for(unsigned t=0;t<16;t++)for(unsigned k=0;k<128;k++)
  if(p[b].p[t].s[k].cond>15)return 3;
 return 2;
}
// 93: files before v4 kept the condition in the low nibble (0-11) and the PCM choice above it.
__attribute__((noinline)) static int upgrade93(Pattern *p,unsigned count){
 static const B code[12]={0,7,8,1,2,11,13,16,20,25,31,38};
 for(unsigned b=0;b<count;b++)for(unsigned t=0;t<16;t++)for(unsigned k=0;k<128;k++){
  B *c=&p[b].p[t].s[k].cond;U lo=*c&15;
  if(lo>11||(*c>>4)>4)return 0;
  *c=code[lo]+(*c>>4)*48;
 }
 return 1;
}
unsigned capacity(void){return sizeof blob;}
unsigned encode(unsigned kind,U generation){
 if(playing||kind>1||!projectOK(&song))return 0;
 U size=kind?sizeof(Pattern):sizeof(Project),n=512+((size+511)&~511u);
 set(blob,0,n);cp(blob,"DGP2",4);blob[4]=kind;blob[5]=4;
 wr(blob+8,generation);wr(blob+12,size);
 cp(blob+512,kind?(void*)cur():(void*)&song,size);wr(blob+16,crc(blob+512,size));
 wr(blob+508,crc(blob,508));return n;
}
int valid(U n,unsigned kind){
 if(kind>1||n>sizeof blob||n<512||rd(blob)!=0x32504744||blob[4]!=kind||blob[5]<1||blob[5]>4||rd(blob+508)!=crc(blob,508))return 0;
 U size=kind?sizeof(Pattern):sizeof(Project);
 if(rd(blob+12)!=size||n!=512+((size+511)&~511u)||rd(blob+16)!=crc(blob+512,size))return 0;
 if(blob[5]<3 && version73(kind?(Pattern*)(blob+512):((Project*)(blob+512))->pat,kind?1:8)>2)return 0;
 // v1 shares the byte layout, with motion lanes reserved and inactive.
 if(blob[5]==1)for(int b=0;b<(kind?1:8);b++){
  Pattern *p=kind?(Pattern*)(blob+512):&((Project*)(blob+512))->pat[b];
  for(int i=0;i<16;i++)for(int j=0;j<128;j++)set(p->p[i].s[j].motion,255,4);
 }
 if(blob[5]<4){
  if(!upgrade93(kind?(Pattern*)(blob+512):((Project*)(blob+512))->pat,kind?1:8))return 0;
  blob[5]=4;wr(blob+16,crc(blob+512,size));wr(blob+508,crc(blob,508));
 }
 return kind?patternOK((Pattern*)(blob+512)):projectOK((Project*)(blob+512));
}
int load(U n,unsigned kind){
 if(playing||!valid(n,kind))return 0;
 snapshot();if(kind)cp(cur(),blob+512,sizeof(Pattern));else {cp(&song,blob+512,sizeof(Project));current=255;overrideMask=0;}
 reset();return 1;
}
#ifndef __wasm__
#include "journal.h"
#endif
