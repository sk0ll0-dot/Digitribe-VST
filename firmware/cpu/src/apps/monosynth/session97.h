// Fixed event buffer in tested DDR. The main thread owns capture and queries.
typedef struct {unsigned ms,data;} Event97;
static Event97 events97[12288] __attribute__((section(".dtbank")));
volatile unsigned armed97;
static unsigned count97,origin97,duration97,id97,full97;
void log97(unsigned key,unsigned data){
 unsigned tag=key==0x3117?0x80000000u:key==0x3122?0x40000000u:key==DT_BPM?0xC0000000u:0;
 if(!tag&&key!=0x3116)return;
 if(count97>=12288){full97=1;return;}
 events97[count97++]=(Event97){systick_get()-origin97,data|tag};
}
// USB only. Begin, finish and read require idle transport.
void session97(const uint8_t *q,uint8_t *r){
 unsigned k=q[5]+128*q[6],a=0,b=0;
 r[7]=q[5];r[8]=q[6];r[9]=0;
 extern volatile unsigned dt_bank_ready;
 if(!dt_bank_ready||!native_enabled||busy92()||!svc_dsp_ready())return;
 if(k==16381){a=armed97;b=count97;}else if(k==16383){
  if(armed97||q[7]!=97)return;
  count97=full97=0;id97=id97%127+1;
  for(unsigned p=0;p<16;p++)for(unsigned j=0;j<P_COUNT;j++)
   events97[count97++]=(Event97){0,0x80000000u|(p<<12)|(j<<8)|pp[p][j]};
  for(unsigned p=0;p<16;p++)for(unsigned j=0;j<4;j++)
   events97[count97++]=(Event97){0,0x40000000u|(p<<12)|(j<<8)|synth63[p][j]};
  events97[count97++]=(Event97){0,0xC0000000u|tempo};
  origin97=systick_get();armed97=1;
 }else{
  if(!id97||q[7]!=id97)return;
  if(k==16382){
   if(armed97){armed97=0;duration97=systick_get()-origin97;}
   a=count97|(full97<<16);b=duration97;
  }else{
   if(armed97||k>=count97)return;
   a=events97[k].ms;b=events97[k].data;
  }
 }
 r[9]=id97;
 for(unsigned i=0;i<5;i++){r[10+i]=(a>>(7*i))&127;r[15+i]=(b>>(7*i))&127;}
}
