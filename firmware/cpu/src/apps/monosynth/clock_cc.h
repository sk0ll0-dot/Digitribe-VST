// AGPL-3.0-or-later. 0 internal, 1 TRS follower, 2 TRS leader.
#define MIDI_ARGS char ch,char key,char val
extern void usb67(unsigned,unsigned,unsigned),pulse67(void);
static unsigned route67,output67,phase67;
static unsigned char held67[16],duration67[16];
static void rt67(unsigned b){svc_midi_send_byte(b);usb67(b,0,0);}
static void out67(unsigned status,unsigned key,unsigned vel){
 svc_midi_send_byte(status);svc_midi_send_byte(key);svc_midi_send_byte(vel);
 usb67(status,key,vel);
}
void note67(unsigned p,unsigned key,unsigned vel,unsigned gate){
 if(!output67)return;
 if(output67==2){static unsigned rng79=79;static const signed char offsets[]={-12,-7,-5,0,3,5,7,12};rng79=rng79*1664525u+1013904223u;int n=(int)key+offsets[rng79>>29];key=n<0?n+12:n>127?n-12:n;}
 if(duration67[p])out67(128+p,held67[p],0);
 out67(144+p,key,vel);held67[p]=key;duration67[p]=gate?gate:1;
}
static void panic67(void){
 for(unsigned p=0;p<16;p++)if(duration67[p]){out67(128+p,held67[p],0);duration67[p]=0;}
}
void tick67(void){
 if(sync_mode==2 && !(phase67++&3))rt67(248);
 for(unsigned p=0;p<16;p++)if(duration67[p]&&!--duration67[p])out67(128+p,held67[p],0);
}
static void incoming_start(MIDI_ARGS){
 if(sync_mode!=1||phase_io)return;
 if(native_enabled)native_transport(1);
 running=true;clock_last=systick_get();if(!native_enabled)ft_set_module_param(0,0x3000,0xfa);
}
static void incoming_continue(MIDI_ARGS){
 if(sync_mode!=1||phase_io)return;
 if(native_enabled)native_transport(1);
 running=true;clock_last=systick_get();if(!native_enabled)ft_set_module_param(0,0x3000,0xfb);
}
static void incoming_stop(MIDI_ARGS){
 if(sync_mode!=1||phase_io)return;
 panic67();if(native_enabled)native_transport(0);
 running=false;if(!native_enabled)ft_set_module_param(0,0x3000,0xfc);
}
static void incoming_tick(MIDI_ARGS){
 if(sync_mode!=1||!running||phase_io)return;
 clock_last=systick_get();if(native_enabled)pulse67();else ft_set_module_param(0,0x3000,0xf8);
}
static void incoming_cc(MIDI_ARGS){
 unsigned cc=(unsigned char)key,v=(unsigned char)val,id;
 if(phase_io||ch!=channel||v>127)return;
 v=2*v+(v>>6);
 if(cc>=16&&cc<=55)id=DT_VOICE+cc-16;
 else if(cc>=70&&cc<=73)id=DT_WAVE+cc-70;
 else if(cc==74){id=DT_REPEAT;v>>=6;}
 else if(cc>=80&&cc<=93){id=DT_MIX;v|=(cc-80)<<8;}
 else if(cc>=94&&cc<=97)id=DT_GAIN+cc-94;
 else return;
 ft_set_module_param(0,id,v);
}
static void part_set(unsigned,unsigned,unsigned);
void in67(unsigned st,unsigned key,unsigned v){
 unsigned c=st&15,p=route67==2?sel:c,type=st&240;
 if(st==248){incoming_tick(0,0,0);return;}
 if(st==250){incoming_start(0,0,0);return;}
 if(st==251){incoming_continue(0,0,0);return;}
 if(st==252){incoming_stop(0,0,0);return;}
 if(phase_io||key>127||v>127||!route67||(route67==2&&c!=channel))return;
 if(type==144||type==128){
  if(type==128)v=0;
  ft_set_module_param(0,V51_HIT,p|(key<<4)|(v<<11)|(6u<<18)|(1u<<23));
  if(v)native_flash[p]=80;
 }else if(type==176){
  unsigned k=key==7?P_LEVEL:key==10?P_PAN:key==71?P_RES:key==72?P_DECAY:key==73?P_ATTACK:key==74?P_TONE:key==91?P_SEND:P_COUNT;
  if(k<P_COUNT)part_set(p,k,v*2+(v>>6));
 }
}
static void on67(MIDI_ARGS){in67(144+(ch&15),key,val);}
static void off67(MIDI_ARGS){in67(128+(ch&15),key,0);}
static void cc67(MIDI_ARGS){if(route67)in67(176+(ch&15),key,val);else incoming_cc(ch,key,val);}
static void register_clock(void){
 ft_register_midi_callback(EVT_CHAN_NOTE_ON,on67);
 ft_register_midi_callback(EVT_CHAN_NOTE_OFF,off67);
 ft_register_midi_callback(EVT_SYS_REALTIME_TIMING_CLOCK,incoming_tick);
 ft_register_midi_callback(EVT_SYS_REALTIME_SEQ_START,incoming_start);
 ft_register_midi_callback(EVT_SYS_REALTIME_SEQ_STOP,incoming_stop);
 ft_register_midi_callback(EVT_SYS_REALTIME_SEQ_CONTINUE,incoming_continue);
 ft_register_midi_callback(EVT_CHAN_CONTROL_CHANGE,cc67);
}
static void clock_task(void){
 if(!running)return;
 if(sync_mode==1&&systick_get()-clock_last>500)incoming_stop(0,0,0);
 if(sync_mode==2){
   clock_acc+=tempo*24;
   if(clock_acc>=60000){clock_acc-=60000;rt67(0xf8);}
 }
}
