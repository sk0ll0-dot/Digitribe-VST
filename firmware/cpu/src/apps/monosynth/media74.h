// USB media protocol. No host-supplied path, sector or executable data.
static unsigned mode74,next74,crc74,token74,time74,entry74;
static uint8_t bytes74[4096] __attribute__((section(".dtbank")));
static const unsigned char logoBits74[1024]={0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,128,192,240,252,254,248,240,224,128,0,0,0,0,128,224,240,248,252,252,240,192,128,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,64,224,240,252,254,255,255,255,191,15,15,143,223,207,243,248,254,127,63,191,31,15,15,63,255,255,255,254,252,240,224,64,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,128,128,192,224,224,240,248,252,252,254,252,248,240,224,192,129,3,135,207,239,223,62,124,121,243,247,99,1,128,226,247,239,255,126,252,255,255,207,7,135,195,225,240,248,254,127,255,254,252,248,240,224,192,192,128,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,7,7,15,31,63,63,127,255,255,255,249,241,224,241,251,255,127,63,31,15,31,57,248,240,224,240,248,252,126,31,15,103,243,241,224,224,208,185,121,60,30,15,31,63,127,253,248,240,248,249,255,255,255,255,127,63,63,31,15,14,6,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,3,7,15,7,3,33,112,248,252,254,254,255,255,204,1,7,143,223,206,228,240,248,252,190,159,15,7,15,223,255,255,254,252,248,240,112,32,1,3,7,3,3,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,3,7,31,63,255,255,255,255,255,127,31,15,7,7,15,63,127,255,255,255,255,255,63,31,7,3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,192,0,0,0,0,0,0,0,128,64,64,64,128,0,0,0,0,64,195,3,1,0,0,0,0,64,192,0,0,0,0,1,7,3,0,0,0,0,0,0,0,128,0,0,0,0,0,0,0,0,0,0,0,0,0,0,192,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,18,21,21,21,9,0,0,0,31,4,10,17,0,0,0,0,15,20,18,17,15,0,0,0,0,0,15,16,16,0,0,0,0,0,15,16,16,0,0,0,14,17,17,17,14,0,0,0,1,15,17,17,8,0,0,0,14,21,21,21,22,0,0,0,31,4,10,17,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};

static unsigned dir74(unsigned c,const char *name,int dir){
 int checksum=-1;
 for(unsigned n=0;n<32&&cluster_ok(c);n++,c=fat_next(c)){
  for(unsigned j=0;j<spc;j++){
   if(!block_read(first(c)+j,sector))return 0;
   for(unsigned k=0;k<512;k+=32){
    uint8_t *e=sector+k;
    if(!*e)return 0;
    // hacktribe is nine characters. Match the complete single LFN record
    // and verify that it belongs to the short entry that follows it.
    if(!name&&e[11]==15){
     static const uint8_t offsets[]={1,3,5,7,9,14,16,18,20};
     checksum=-1;
     if(e[0]==0x41&&!u16(e+22)){
      unsigned i=0;
      while(i<9&&(u16(e+offsets[i])|32)==(unsigned)"hacktribe"[i])i++;
      if(i==9)checksum=e[13];
     }
     continue;
    }
    int expected=checksum;checksum=-1;
    if((e[11]&8)||*e==229)continue;
    if(name){if(memcmp(e,name,11))continue;}
    else{
     uint8_t sum=0;
     for(unsigned j=0;j<11;j++)sum=((sum>>1)|(sum<<7))+e[j];
     if(expected!=sum)continue;
    }
    if(!!(e[11]&16)!=dir||(!dir&&((e[11]&1)||u32(e+28)!=8192)))return 0;
    return ((unsigned)u16(e+20)<<16)|u16(e+26);
   }
  }
 }
 return 0;
}
// Validate chain length, including EOC. Retain only the requested range.
static int chain74(unsigned c,unsigned size,unsigned start,unsigned count){
 fat_cached=~0u;
 for(unsigned at=0;at<size;at+=spc){
  if(!cluster_ok(c))return 0;
  for(unsigned j=0;j<spc;j++)if(at+j-start<count)map69[at+j-start]=first(c)+j;
  c=sv_fat_next(c);
 }
 return c>=0xffffff8u;
}
static unsigned logo74(void){
 if(!g_shift_held)return 9;
 unsigned c=dir74(dir74(dir74(root74,"KORG       ",1),0,1),"DGTBOOT BIN",0);
 if(!chain74(c,16,0,16))return 5;
 uint8_t *old=buffer(),*image=old+8192;
 for(unsigned i=0;i<16;i++)if(!block_read(map69[i],old+512*i))return 5;
 unsigned sum=crc32(old,8188);
 if(sum!=u32(old+8188)||memcmp(old+8184,"DGB1",4))return 6;
 if(sum==0x48ff3c96)return 0;
 if(sum!=0x5bdb0fde||crc32(old+6061,1024)!=0xbcb71c00)return 6;
 memcpy(image,old,8192);memcpy(image+6061,bytes74,1024);
 if(crc32(image,8188)!=0x48ff3c96)return 6;
 put32(image+8188,0x48ff3c96);
 if(!g_shift_held)return 9;
 for(unsigned i=11;i<16;i++){
  if(i==14)continue;
  if(!sec_put(map69[i],image+512*i)){
   unsigned fail=0;
   for(unsigned k=11;k<=i;k++)if(k!=14&&!sec_put(map69[k],old+512*k))fail=1;
   return fail?11:10;
  }
 }
 return 0;
}
static unsigned append74(void){
 uint8_t *head=buffer(),*rec=head+512;
 if(ro74||!cluster_ok(bank70)||!block_read(first(bank70),head))return 5;
 unsigned n=u32(head+8);
 if(memcmp(head,"DTSMP070",8)||crc32(head,508)!=u32(head+508))return 6;
 if(n>=256)return 7;
 if(!chain74(bank70,2305,1+n*9,9))return 5;
 memset(rec,0,512);memcpy(rec,"DTPCM001",8);put32(rec+40,n+1);
 for(unsigned i=0;i<8;i++){
  uint8_t *p=bytes74+512*i;put32(rec+8+4*i,crc32(p,512));
  if(!sec_put(map69[i+1],p))return 12;
 }
 put32(rec+508,crc32(rec,508));
 if(!sec_put(map69[0],rec))return 12;
 memcpy(rec,head,512);put32(rec+8,n+1);put32(rec+508,crc32(rec,508));
 if(!sec_put(first(bank70),rec))return sec_put(first(bank70),head)?12:13;
 entry74=n+1;return 0;
}
static void pump74(void){
 if(mode74<4){
  memcpy(stage70,bytes74,4096);pcm_pos=0;pcm_slot=mode74;
  live74=1;phase_io=PCM;tx_time=systick_get();ft_set_module_param(0,0x3104,pcm_slot);return;
 }
 save_ready=0;result74=5;
 if(card_init()){find_files();if(fs_ok)result74=mode74==4?append74():logo74();}
 phase_io=0;record62(22,mode74+1,result74,entry74);gui_post(result74?"USB media error":"USB media done");
}
static unsigned media_cmd74(const uint8_t *q){
 unsigned cmd=q[4],now=systick_get();
 if(cmd==19)return result74;
 if(phase_io||sv_phase||UP_WRITING(up_phase)||up_phase==UP_RECV||running||recording||sync_mode==1||!svc_dsp_ready())return 1;
 if(cmd==16){
  if(q[5]>5||q[10]>15)return 2;
  if(q[5]==5&&!g_shift_held)return 9;
  mode74=q[5];next74=entry74=crc74=0;time74=now;
  for(unsigned i=0;i<5;i++)crc74|=(unsigned)q[6+i]<<(7*i);
  token74=token74%127+1;result74=15;return 0;
 }
 if(result74!=15||now-time74>15000)return 2;
 unsigned count=mode74==5?4:16;
 if(cmd==17){
  unsigned sum=0;
  for(unsigned i=5;i<300;i++)sum+=q[i];
  if((sum&127)!=q[300]||q[6]!=token74||q[5]!=next74||next74>=count)return 3;
  const uint8_t *s=q+7;
  for(unsigned j=0;j<256;j++)bytes74[256*next74+j]=s[(j/7)*8+1+j%7]|(((s[(j/7)*8]>>(j%7))&1)<<7);
  next74++;time74=now;return 0;
 }
 if(q[5]!=token74||next74!=count||(crc32(bytes74,count*256)^mode74)!=crc74)return 4;
 if(mode74==5&&memcmp(bytes74,logoBits74,1024))return 6;
 phase_io=MEDIA74;result74=14;gui_post("USB transfer");return 0;
}
void media_reply74(const uint8_t *q,uint8_t *r){
 r[4]=72;r[8]=media_cmd74(q);r[9]=token74;r[10]=next74;
 r[11]=entry74&127;r[12]=entry74>>7;
}
