#define start groove_start
// SPDX-License-Identifier: AGPL-3.0-or-later
extern void trace76(unsigned,unsigned,unsigned);
#define TRACE76(p,c) trace76((p)+1,c,song.active+1)
#include "groove.c"
static U kind66,step66,lane66,repeat66,cliptype66;
static U acc,part,page5,scenesMode;
extern void ft_set_module_param(unsigned short,unsigned short,int);
/* VST: a host array instead of the linker symbols around the DDR bank */
static U host_bank[4];
#define _bank_begin host_bank
#define _bank_end (host_bank+4)
volatile unsigned dt_bank_ready __attribute__((section(".data.native_ready")))=0;
int native_init(void){
 // The board startup configures DDR before calling app_init.
 volatile U *p=_bank_begin;
 while(p<_bank_end){*p=((U)p)^0xa55ac33cu;p++;}
 for(p=_bank_begin;p<_bank_end;p++)if(*p!=(((U)p)^0xa55ac33cu))return 0;
 for(p=_bank_begin;p<_bank_end;p++)*p=0;
 for(p=_bank_begin;p<_bank_end;p++)if(*p)return 0;
 init();
 static const U mask[4]={0x04090401,0x10101010,0x04484009,0x55555555};
 for(U b=0;b<8;b++){
   // 61: the note is set on all 64 steps (60 set it on 1-32 only, so 33-64 kept the
   // default 36-39: owner's E2S, the second half of a 64-step part played at another pitch).
   for(U i=0;i<4;i++)for(U j=0;j<128;j++){
    Step *s=&song.pat[b].p[i].s[j];
    s->on=j<32&&((mask[i]>>j)&1);s->note=60+(i==2?b:0);
    if(i==3)s->vel=55;
    if(j==30&&b&1)s->rat=3;
   }
   sceneSet(b,b,0);sceneSet(b+8,b,8);
 }
 kind66=repeat66=1;modeSet(1);dt_bank_ready=1;
 return 1;
}
extern unsigned systick_get(void);
static U drop68,keep68;
void break68(U mask){drop68=384;keep68=mask;}
static U step_last;
void native_transport(U run){
 acc=0;step_last=systick_get();
 drop68=0;if(run)start();else stop();
 ft_set_module_param(0,0x3110,!!run);
}
U native_pad(U pad,U shift,U menu){
 if(pad>15)return 0;
 if(menu&&pad==15){scenesMode^=1;return 0x400|scenesMode;}
 if(shift){part=pad;return 0x100|part;}
 if(menu){page5=pad&7;return 0x200|page5;}
 if(scenesMode){sceneLaunch(pad);return 0x300|pad;}
 Step *s=&cur()->p[part].s[page5*16+pad];
 s->on^=1;if(s->note<36)s->note=60;
 // 56: a step set past the part length extends it to the end of that page
 if(s->on&&cur()->p[part].len<page5*16+pad+1)cur()->p[part].len=page5*16+16;
 return (page5*16+pad)|(s->on?0x500:0x600);
}
unsigned char native_flash[16];
// 61: driven by the real time since the last call. The 1 ms tick is a flag, so a main-loop pass
// longer than 1 ms (screen redraw) used to lose milliseconds and slow the sequencer down.
extern void tick67(void),note67(U,U,U,U);
static U ext67;
U native_step(U bpm){
 U now=systick_get(),ms=now-step_last;step_last=now;
 if(!playing)return 0;
 if(bpm<40)bpm=40;
 if(bpm>250)bpm=250;
 if(ms>20)ms=20;                       // after a long stall: catch up at most 20 ms, no burst
 if(ext67)acc+=240000;else acc+=96*bpm*ms;
 U sent=0;
 while(acc>=60000){
  acc-=60000;tick67();
  if(!(ticks()%24))ft_set_module_param(0,0x3112,(ticks()/24)%32);
  U n=tick();
  for(U i=0;i<n;i++){
   Event *e=events+i;if(e->type!=1)continue;
   U vel=(e->vel*e->v[0]+63)/127;if(drop68&&!(keep68&(1u<<e->part)))vel>>=3;
   if(!vel)continue;
   // Digitribe 51: one voice per part. part | note<<4 | vel<<11 | gate<<18.
   ft_set_module_param(0,0x3116,(e->part&15)|((U)(e->note&127)<<4)|(vel<<11)|((U)(e->gate&31)<<18)|((U)(cur()->p[e->part].s[e->step].cond/48)<<24));
   note67(e->part,e->note,vel,e->gate);native_flash[e->part&15]=80;sent++;
  }
  if(drop68)drop68--;
 }
 return sent;
}
// Live take is a quantized overdub. Leave parameter locks intact.
void native_length(U len){if(len&&len<=128)cur()->p[part].len=len;}
U native_note(U pad,U vel){
 Part *r=&cur()->p[part];
 U step=(cycle*cur()->length+(elapsed+12)/24)%r->len;
 Step *s=&r->s[step];
 s->note=48+pad;s->vel=vel?(vel>127?127:vel):96;s->micro=8;s->on=1;
 ft_set_module_param(0,0x3116,(part&15)|((48+pad)<<4)|((U)s->vel<<11)|(6u<<18)|((U)(s->cond/48)<<24));
 native_flash[part&15]=80;
 return step+1;
}
// Digitribe 51 UI accessors. All called from the main loop.
U native_part(void){return part;}
void native_select(U t){if(t<16)part=t;}
U native_page(void){return page5;}
void native_set_page(U p){page5=p&7;}
// 56: swing 0..8 (ticks of 1/96 on odd 16ths), stored in the pattern
U native_swing(void){return cur()->swing;}
// 56: chance per step, 5..100 % in steps of 5. Turning it also switches the step on.
U native_chance(U k,int d){
 if(k>127)return 0;
 Step *s=&cur()->p[part].s[k];int p=s->prob+5*d;
 s->on=1;if(s->note<36)s->note=60;
 s->prob=p<5?5:p>100?100:p;
 if(cur()->p[part].len<k+1)cur()->p[part].len=(k|15)+1;
 return s->prob;
}
// 60: chance from the spare far-right knob (one held step, or every step of the part) and a global on/off.
U native_set_chance(U t,U k,U c){
 if(t>15)return 0;
 c=c<5?5:c>100?100:c;
 for(U i=0;i<128;i++)if(k<128?i==k:cur()->p[t].s[i].on)cur()->p[t].s[i].prob=c;
 return c;
}
U native_chance_toggle(void){chance_off^=1;return !chance_off;}
// 93: trig condition of a step, 0-45 (groove.c). Turning it also switches the step on.
U native_cond93(U k,int d){
 if(k>127)return 0;
 Step *s=&cur()->p[part].s[k];U c=(U)((int)(s->cond%48)+46+d)%46;
 s->cond=s->cond/48*48+c;s->on=1;if(s->note<36)s->note=60;
 if(cur()->p[part].len<k+1)cur()->p[part].len=(k|15)+1;
 return c;
}
U native_step_cond93(U t,U k){return t<16&&k<128?cur()->p[t].s[k].cond%48:0;}
void native_fill93(U on){fillOn=!!on;}
U native_step_prob(U t,U k){return t<16&&k<128?cur()->p[t].s[k].prob:100;}
void native_set_swing(U v){if(v<=8)cur()->swing=v;}
U native_step_on(U t,U k){return t<16&&k<128&&cur()->p[t].s[k].on;}
U native_len(U t){return t<16?cur()->p[t].len:0;}
U native_playhead(U t){return playing?indexOf(t):255;}
U native_muted(U t){return (muteMask()>>t)&1;}
void native_mute(U t){if(t<16){if(modeGet()==1&&sceneNow()<16)mixerMask(muteMask()^(1u<<t));else cur()->p[t].mute^=1;}}
void native_erase(U t){if(t<16)for(U k=0;k<128;k++)cur()->p[t].s[k].on=0;}
U native_scenes(void){return scenesMode;}
void native_set_scenes(U on){scenesMode=!!on;}
void native_scene(U n){sceneLaunch(n);}
U pattern62(void){return song.active;}
U native_scene_now(void){return sceneNow();}
U native_scene_next(void){return sceneNext();}
// Digitribe 53 engine memory: last settings of every engine for every part, with
// the time they were stored (ms, 0 = never). Lives in the DDR bank with the song.
unsigned char native_mem[16][16][16];
unsigned native_mem_at[16][16];
// 61: note per step. Setting a note also switches the step on (like chance).
U native_step_note(U t,U k){return t<16&&k<128?cur()->p[t].s[k].note:60;}
U native_set_note(U k,U n){
 if(k>127)return 0;
 Step *s=&cur()->p[part].s[k];
 s->note=n<24?24:n>108?108:n;s->on=1;
 if(cur()->p[part].len<k+1)cur()->p[part].len=(k|15)+1;
 return s->note;
}
// Every step of the part (on or off) gets the note: fixes parts whose halves differ.
U native_part_note(U n){
 n=n<24?24:n>108?108:n;
 for(U k=0;k<128;k++)cur()->p[part].s[k].note=n;
 return n;
}
// The note a part plays: its first step that is on, else step 1.
U native_lead_note(U t){
 if(t>15)return 60;
 for(U k=0;k<128&&k<cur()->p[t].len;k++)if(cur()->p[t].s[k].on)return cur()->p[t].s[k].note;
 return cur()->p[t].s[0].note;
}
U native_part_shift(int d){ U lo=127,hi=0; Part *q=&cur()->p[part];
 for(U k=0;k<128;k++){U n=q->s[k].note; if(n<lo)lo=n; if(n>hi)hi=n;}
 if((int)lo+d<24||(int)hi+d>108)return native_lead_note(part);   /* keep the shape: refuse rather than squash */
 for(U k=0;k<128;k++)q->s[k].note=(U)((int)q->s[k].note+d);
 return native_lead_note(part);}

// Pattern clipboard includes sequencer data only. Project snapshots are stopped-only.
static Pattern clip66;
U launch75(U id){if(id<8)launch(id);return waiting==255&&queue<8?queue+1:0;}
U motion75(U lock,int d){Step *s=&cur()->p[part].s[step66];B *v=lock?&s->lock[lane66]:&s->motion[lane66];if(d){int x=(*v==255?64:*v)+d;*v=d==999?255:x<0?0:x>127?127:x;}return *v;}
U info66(U k){
 Part *r=cur()->p+part;
 U n=0;
 for(U i=0;i<128;i++)n+=r->s[i].motion[lane66]!=255||r->s[i].lock[lane66]!=255;
 U list[]={song.active+1,cur()->length,step66+1,kind66,0,0,repeat66,song.nchain,mode==2,lane66,n};
 return k<11?list[k]:0;
}
U edit66(U k,int d){
 Part *r=cur()->p+part;
 Step *s=r->s+step66;
 if(!k){launch((song.active+d+8)&7);return 1;}
 if(playing)return 0;
 switch(k){
 case 1:if(cur()->length+d>=1&&cur()->length+d<=128)cur()->length+=d;break;
 case 2:step66=(step66+d)&127;break;
 case 3:case 4:{
  U type=kind66;
  if(!type)return 0;
  void *p=type==1?(void*)s:type==2?(void*)r:(void*)cur();
  U size=type==1?sizeof(Step):type==2?sizeof(Part):sizeof(Pattern);
  if(k==3){cp(&clip66,p,size);cliptype66=type;}
  else {if(cliptype66!=type)return 0;snapshot();cp(p,&clip66,size);reset();}
  break;}
 case 5:if(!undo())return 0;modeSet(1);break;
 case 6:repeat66=1+((repeat66-1+d)&15);break;
 case 7:
  if(d>0){
   if(song.nchain+repeat66>64)return 0;
   snapshot();for(U i=0;i<repeat66;i++)song.chain[song.nchain++]=song.active;
  }else{if(!song.nchain)return 0;snapshot();song.chain[--song.nchain]=0;}
  break;
 case 8:if(mode!=2&&!song.nchain)return 0;modeSet(mode==2?1:2);break;
 case 9:lane66=(lane66+d)&3;break;
 case 10:snapshot();for(U i=0;i<128;i++)r->s[i].motion[lane66]=r->s[i].lock[lane66]=255;base();break;
 case 11:kind66=1+((kind66+2+d)%3);break;
 case 13:modeSet(1);break;
 case 12:canUndo=0;modeSet(1);break;
 default:return 0;
 }
 return 1;
}
void write66(U k,U lane,U value){
 if(k<128){Step *s=&cur()->p[part].s[k];s->lock[lane]=value;s->on=1;}
 else if(playing)cur()->p[part].s[indexOf(part)].motion[lane]=value;
}

void pulse67(void){ext67=1;native_step(120);ext67=0;}

static U random68,hits68;
static U next68(void){random68=hash(random68+0x9e3779b9);return random68;}
U groove68(U op,int d,U *notes){
 Part *r=cur()->p+part;
 U len=r->len;
 if(op==0){
  if(d)r->reserved=(r->reserved&240)|(((r->reserved&15)+10+d)%10);
  return r->reserved&15;
 }
 if(op==1){
  if(d)r->reserved=(r->reserved&15)|((((r->reserved>>4)+9+d)%9)<<4);
  return r->reserved>>4;
 }
 if(hits68>len)hits68=len;
 if(op==2){hits68=(hits68+len+1+d)%(len+1);return hits68;}
 if(playing||!notes)return 0;
 snapshot();
 for(U i=0;i<len;i++){
  Step *s=r->s+i;
  if(op==3)s->on=(i*hits68%len)<hits68;
  if(op==4)s->on=next68()%100<s->prob;
  if(op==5&&s->on)s->note=notes[next68()%15];
 }
 return 1;
}

// cond = (inherit or PCM 1..4) * 48 + trig condition (groove.c).
U sample73(U k,int d){
 if(k>=128)k=step66;
 Step *s=&cur()->p[part].s[k];
 U choice=(s->cond/48+5+d)%5;
 if(d){
  s->cond=s->cond%48+choice*48;
  s->on=1;if(cur()->p[part].len<=k)cur()->p[part].len=(k|15)+1;
  if(!playing)ft_set_module_param(0,0x3116,part|(s->note<<4)|(100u<<11)|(6u<<18)|(choice<<24));
 }
 return choice;
}
