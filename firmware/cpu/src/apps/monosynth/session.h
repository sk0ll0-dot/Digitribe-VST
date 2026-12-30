// AGPL-3.0-or-later. Stopped-only project transfers.
#ifndef DT_SIM
#include "svc_systick.h"
#include "svc_midi.h"
#include "mmc.h"
#endif
#include "card.h"
enum { IDLE, SNAP, FETCH, BEGIN_LOAD, SEND, CHECK, PCM, PCM_DONE, TAKE72, MEDIA74 };
static bool fallback_used;
static uint32_t save_stamp;
static unsigned phase_io,word_no,slot_io,wait_io,gen_io;
static uint32_t stamp,tx_time;
static unsigned sync_mode,channel,tempo=174,clock_acc,clock_last;
static unsigned auto62,loaded62;
static unsigned take72,restore72,meta72;
static unsigned id70,active70,pcm_slot;
static uint8_t stage70[4096] __attribute__((section(".dtbank")));
static unsigned live74,result74;
static void finish_io(char *msg){
 if(live74){live74=0;result74=!strcmp(msg,"PCM loaded")?0:8;record62(22,pcm_slot+1,result74,0);}
 if(restore72){record62(21,take72+1,!strcmp(msg,"PCM loaded")?0:8,pcm_slot+1);restore72=0;}
 if(active70){record62(19,id70+1==256?0:id70+1,!strcmp(msg,"PCM loaded")?0:8,pcm_slot+1);active70=0;}
 auto62=0;phase_io=wait_io=0;gui_post(msg);
}
static void query(unsigned id){
 wait_io=id;stamp=systick_get();ft_get_module_param(0,id);
}
static void card_action(unsigned action){
 if(running||recording||phase_io){gui_post("Stop & disarm");return;}
 if(action==2&&!DT_CARD_WRITE){gui_post("Read only");return;}
 if(action==2&&fallback_used){gui_post("Backup locked");return;}
 if(!card_init()||!find_files()){gui_post("SD unavailable");return;}
 if(action==2&&!media_stamp(&save_stamp)){gui_post("SD read error");return;}
 int newest=latest_slot();
 if(newest==-2){gui_post("SD read error");return;}
 if(!action){gui_post(newest<0?"SD empty":"Set found");return;}
 word_no=0;
 if(action==1){
   if(newest<0||read_slot(newest)<0){gui_post("No valid set");return;}
   slot_io=newest;
   phase_io=BEGIN_LOAD;ft_set_module_param(0,0x4000,2);
 }else{
   int prev=newest<0?0:read_slot(newest);
   if(prev<0){gui_post("SD read error");return;}
   slot_io=newest==0?1:0;gen_io=(prev+1)&65535;
   phase_io=SNAP;ft_set_module_param(0,0x4000,65536+gen_io);
 }
 gui_post("Please wait");query(0x4000);
}
static unsigned pcm_pos;
static uint32_t pcm_sector[8],pcm_crc[8];
#include "source90.h"
#include "boot83.h"
static void import_pcm(unsigned part){
 if(running||recording||phase_io||part>3){gui_post("Stop & disarm");return;}
 if(!(auto62&&use83)&&(!card_init()||!find_files())){
   // Retry only before opening the first slot. Never mix sources mid-kit.
   if(!auto62||part||!card_init()||!find_files()){gui_post("SD unavailable");return;}
 }
 if(auto62&&part==0&&(PULSE90||kit83)){
   if(!check83()){gui_post("Kit invalid");return;}
   use83=1;
 }
 if(auto62&&use83){
   memcpy(pcm_sector,sectors83+part*8,32);memcpy(pcm_crc,checks83+part*8,32);
   goto send_slot;
 }
 uint32_t c=sample_cluster[part];
 if(!cluster_ok(c)||!block_read(first(c),sector)||memcmp(sector,"DTPCM001",8)){
   gui_post("No sample");return;
 }
 for(unsigned i=0;i<8;i++)pcm_crc[i]=u32(sector+8+4*i);
 for(unsigned i=1;i<=8;i++){
   if(i%spc==0)c=fat_next(c);
   if(!cluster_ok(c)){gui_post("Sample chain");return;}
   pcm_sector[i-1]=first(c)+i%spc;
   if(!block_read(pcm_sector[i-1],sector)||crc32(sector,512)!=pcm_crc[i-1]){
     gui_post("Sample CRC");return;
   }
 }
 if(fat_next(c)<0x0ffffff8u){gui_post("Sample size");return;}
send_slot:
 pcm_slot=part;pcm_pos=0;phase_io=PCM;tx_time=systick_get();
 ft_set_module_param(0,0x3104,part);gui_post("Loading PCM");
}
static void reply_io(uint16_t module,uint16_t id,int32_t value){
 if(module||!phase_io||id!=wait_io)return;
 wait_io=0;
 if(phase_io==PCM_DONE&&restore72){finish_io((unsigned)value==meta72?"PCM loaded":"PCM failed");return;}
 if(phase_io==PCM_DONE){if(auto62 && (value&(1<<pcm_slot)))loaded62++;finish_io(value&(1<<pcm_slot)?"PCM loaded":"PCM failed");return;}
 if(phase_io==SNAP&&value==1){phase_io=FETCH;return;}
 if(phase_io==FETCH){
   project[word_no*2]=value;project[word_no*2+1]=value>>8;
   word_no++;return;
 }
 if(phase_io==BEGIN_LOAD&&value==2){phase_io=SEND;tx_time=systick_get();return;}
 // One retry on semantic rejection only. Never retry a timeout.
 if(phase_io==CHECK&&value==4&&slot_io<2){
   unsigned other=slot_io^1;
   slot_io=2;fallback_used=true;
   if(read_slot(other)<0){finish_io("Set rejected");return;}
   word_no=0;phase_io=BEGIN_LOAD;gui_post("Trying backup");
   ft_set_module_param(0,0x4000,2);query(0x4000);return;
 }
 if(phase_io==CHECK&&value==3){
   fallback_used=slot_io==2;
   tempo=u16(project+6);scope=project[9];input_mode=0;
   if(project[240]==0xd7){
     base_color=project[241]&7;pad_color=project[242]&3;
     rec_id=project[243];if(rec_id==2||rec_id==9||rec_id==10)rec_id=255;channel=project[244]&15;
     sync_mode=project[245]%3;meter_set(project[246]==1);base_pending=12;pad_pending=32;
   }
   finish_io(fallback_used?"Backup loaded":"Loaded");return;
 }
 finish_io("Transfer error");
}
static void pump_io(void){
 if(!phase_io)return;
 if(wait_io){if(systick_get()-stamp>500)finish_io("DSP timeout");return;}
 if(phase_io==PCM && systick_get()!=tx_time){
   tx_time=systick_get();
   if(pcm_pos==4096){phase_io=PCM_DONE;query(restore72?0x3130+pcm_slot:0x3104);return;}
   unsigned j=pcm_pos/512;
   if(!live74&&!active70&&!restore72&&!(pcm_pos%512)&&(!block_read(pcm_sector[j],sector)||crc32(sector,512)!=pcm_crc[j])){
     finish_io("Sample changed");return;
   }
   ft_set_module_param(0,0x3200+pcm_pos/2,u16((live74||active70||restore72)?stage70+pcm_pos:sector+pcm_pos%512));pcm_pos+=2;
 }else if(phase_io==FETCH){
   if(word_no<1536){query(0x4100+word_no);return;}
   if(!intact()||u16(project+4)!=gen_io){finish_io("CRC failed");return;}
   project[240]=0xd7;project[241]=base_color;project[242]=pad_color;
   project[243]=rec_id;project[244]=channel;project[245]=sync_mode;project[246]=meter_enabled;
   uint32_t crc=crc32(project,3068);
   for(unsigned i=0;i<4;i++)project[3068+i]=crc>>(8*i);
   // Refuse to use stale sector locations if the volume changed during transfer.
   uint32_t current;
   if(!find_files()||!media_stamp(&current)||current!=save_stamp){
       finish_io("Card changed");return;
   }
   finish_io(write_slot(slot_io)?"Saved + checked":"Write failed");
 }else if(phase_io==SEND&&systick_get()!=tx_time){
   tx_time=systick_get();
   if(word_no<1536){ft_set_module_param(0,0x4100+word_no,u16(project+word_no*2));word_no++;}
   else {phase_io=CHECK;ft_set_module_param(0,0x4000,3);query(0x4000);}
 }
}
#include "clock_cc.h"
