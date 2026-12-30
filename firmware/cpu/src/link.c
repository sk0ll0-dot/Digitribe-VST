// SPDX-License-Identifier: AGPL-3.0-or-later
#include <stdint.h>
extern volatile unsigned dt_ack,dt_version,dt_lcd,dt_slow,dt_dsp_seen,dt_spi_fault;
extern _Bool svc_dsp_ready(void);
extern unsigned systick_get(void);
extern void svc_midi_send_byte(uint8_t);
extern unsigned dt_saved;
__attribute__((noinline)) unsigned dt_reply(const uint8_t *q,unsigned n,uint8_t *r){
 // 51: cmd 1 status, 2 map, 5 function table page (6 bytes); 3 bind button, 4 bind role (8 bytes, tag last).
 // 55: cmd 8 update begin (16 bytes), 9 data block (302), 10 commit, 11 status, 12 abort (6).
 if(n<6||q[0]!=125||q[1]!=68||q[2]!=71||q[3]!=1)return 0;
 unsigned cmd=q[4],tag=q[n-1];
 if(!(((cmd==1||cmd==2||cmd==5||cmd==10||cmd==11||cmd==12)&&n==6)||((cmd==3||cmd==4)&&n==8)||(cmd==8&&(n==16||n==26))||(cmd==9&&n==302)||(cmd==13&&n==7)||(cmd==14&&n==9)||(cmd==15&&n==8)||(cmd==16&&n==12)||(cmd==17&&n==302)||(cmd==18&&n==7)||(cmd==19&&n==6)||(cmd==20&&n==13)||(cmd==21&&n==9))||tag>127)return 0;
 for(unsigned i=5;i<n;i++)if(q[i]>127)return 0;
#ifdef USB_PROBE
 unsigned flags=32,v=0,t=0,sum=0;
 r[8]=r[9]=0;
#else
 extern volatile unsigned dt_bank_ready;
 unsigned flags=(dt_bank_ready<<6)|dt_ack|(dt_lcd<<1)|(dt_dsp_seen<<2)|(svc_dsp_ready()<<3)|(dt_slow<<4);
 unsigned v=dt_version,t=systick_get(),sum=0;
 r[8]=dt_spi_fault;r[9]=dt_saved;
#endif
 for(unsigned i=0;i<5;i++)r[i]=q[i];
 r[5]=tag;r[4]=65;r[6]=92;r[7]=flags;
 for(unsigned i=0;i<5;i++){r[10+i]=(v>>(7*i))&127;r[15+i]=(t>>(7*i))&127;}
 if(cmd==2){extern void map_reply50(uint8_t*);r[4]=66;map_reply50(r);}
 if(cmd==13){   // 59: unknown panel MCU messages (battery / power search), one entry per request
  extern uint8_t dt_panel_unknown[8][5],dt_panel_n;extern uint16_t dt_panel_count[8];
  unsigned i=q[5]&7,d=0,x=0;r[4]=69;r[8]=i;r[9]=dt_panel_n;
  if(i<dt_panel_n){d=dt_panel_unknown[i][1]<<24|dt_panel_unknown[i][2]<<16|dt_panel_unknown[i][3]<<8|dt_panel_unknown[i][4];x=dt_panel_unknown[i][0]|(unsigned)dt_panel_count[i]<<8;}
  for(unsigned k=0;k<5;k++){r[10+k]=(d>>(7*k))&127;r[15+k]=(x>>(7*k))&127;}
  for(unsigned k=0;k<20;k++)sum+=r[k];
  r[20]=(-sum)&127;return 21;
 }
 if(cmd==21){
#ifndef USB_PROBE
  extern void session97(const uint8_t*,uint8_t*);r[4]=68;session97(q,r);
#else
  return 0;
#endif
 }else if(cmd==20){
#ifndef USB_PROBE
  extern void editor80(const uint8_t*,uint8_t*);r[4]=73;editor80(q,r);
#else
  return 0;
#endif
 }else if(cmd>=16){
#ifndef USB_PROBE
  extern void media_reply74(const uint8_t*,uint8_t*);media_reply74(q,r);
#else
  return 0;
#endif
 }else if(cmd==15){
#ifndef USB_PROBE
  extern unsigned logs62(unsigned,unsigned,uint8_t*);
  r[4]=71;for(unsigned i=8;i<20;i++)r[i]=0;
  r[8]=logs62(q[5],q[6],r);
#else
  return 0;
#endif
 }else if(cmd==14){
#ifndef USB_PROBE
  extern unsigned backup62(unsigned,uint8_t*);
  r[4]=70;r[9]=r[18]=r[19]=0;
  r[8]=backup62(q[5]|q[6]<<7|q[7]<<14,r+10);
  if(r[8])for(unsigned k=10;k<20;k++)r[k]=0;
#else
  return 0;
#endif
 }else if(cmd>=8){
#ifndef USB_PROBE
  extern void update_reply(const uint8_t*,unsigned,uint8_t*);update_reply(q,n,r);
#endif
 }
 else if(cmd>=3){extern void bind_reply51(uint8_t,uint8_t,uint8_t,uint8_t*);r[4]=cmd==5?67:66;bind_reply51(cmd,q[5],n==8?q[6]:0,r);}
 for(unsigned i=0;i<20;i++)sum+=r[i];
 r[20]=(-sum)&127;
 return 21;
}
void dt_sysex(char *q,unsigned long n){
 if(n>=5&&(uint8_t)q[4]>=16)return;
 uint8_t r[21];
 if(dt_reply((uint8_t*)q,n,r)){
  svc_midi_send_byte(240);
  for(unsigned i=0;i<21;i++)svc_midi_send_byte(r[i]);
  svc_midi_send_byte(247);
 }
}

// Cable 0, USB MIDI 1.0 event packets. Called once per 4-byte OUT event.
// Caller owns the endpoint and a 32-byte IN buffer. Reset on bus reset.
// 55: whole SysEx messages up to 320 bytes (update blocks are 304 with F0/F7).
static unsigned used,live;
static uint8_t input[320];
void dt_usb_reset(void){used=live=0;}
unsigned dt_usb_event(const uint8_t *e,uint8_t *out){
 uint8_t reply[23];
 unsigned cin=e[0]&15,take=cin==4||cin==7?3:cin==6?2:cin==5?1:0;
 if(!take){
  extern void in67(unsigned,unsigned,unsigned);
  if(e[0]==cin && cin==(e[1]>>4) && (cin==8||cin==9||cin==11||cin==15))
   in67(e[1],e[2],e[3]);
  return 0;
 }
 if(e[1]==240){used=0;live=1;}
 if(!live)return 0;
 for(unsigned i=1;i<=take;i++){
  if(e[i]==247){
   live=0;
   if(used<2||!dt_reply(input+1,used-1,reply+1))return 0;
   reply[0]=240;reply[22]=247;
   for(unsigned i=0;i<8;i++){
    out[4*i]=i==7?6:4;
    for(unsigned j=0;j<3;j++)out[4*i+j+1]=(3*i+j<23)?reply[3*i+j]:0;
   }
   return 32;
  }
  if(used==sizeof input){live=0;return 0;}
  input[used++]=e[i];
 }
 if(cin!=4)live=0;
 return 0;
}
