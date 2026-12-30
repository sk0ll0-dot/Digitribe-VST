// Fixed bank. Read all eight verified PCM sectors before replacing a live slot.
static unsigned c70,at70,dest70;
static const char *const result70[]={"PCM loaded","No DTSAMPLE.DGT","Bad bank header","Empty sample","Sample chain","Sample CRC","Stop and disarm","Transfer busy","DSP transfer failed","SD read error"};
static void report70(unsigned code){
 record62(19,(id70+1)&255,code,dest70+1);
 gui_post(result70[code]);gui_dirty=1;
}
static void begin70(void){
 dest70=(sel+(trim65[sel]>>22))&3;
 if(running||recording||sync_mode==1){report70(6);return;}
 if(phase_io||sv_phase||UP_WRITING(up_phase)||up_phase==UP_RECV||!svc_dsp_ready()){report70(7);return;}
 if(!card_init()){report70(9);return;}
 find_files();
 if(!fs_ok||!cluster_ok(bank70)){report70(1);return;}
 if(!block_read(first(bank70),sector)){report70(9);return;}
 if(memcmp(sector,"DTSMP070",8)||u32(sector+508)!=crc32(sector,508)||u32(sector+8)>256){report70(2);return;}
 if(id70>=u32(sector+8)){report70(3);return;}
 c70=bank70;at70=0;fat_cached=~0u;sv_phase=5;gui_post("Reading sample");
}
static void pump70(void){
 unsigned start=1+9*id70;
 for(unsigned n=0;n<64;n++){
  if(!cluster_ok(c70)){sv_phase=0;report70(4);return;}
  for(unsigned j=0;j<spc;j++){
   unsigned k=at70+j-start;
   if(k<=8)map69[k]=first(c70)+j;
  }
  at70+=spc;c70=sv_fat_next(c70);
  if(at70<2305)continue;
  sv_phase=0;
  if(c70<0xffffff8u){report70(4);return;}
  if(!block_read(map69[0],sector)){report70(9);return;}
  if(memcmp(sector,"DTPCM001",8)||u32(sector+40)!=id70+1||crc32(sector,508)!=u32(sector+508)){report70(2);return;}
  for(unsigned i=0;i<8;i++){
   uint8_t *p=stage70+512*i;
   if(!block_read(map69[i+1],p)){report70(9);return;}
   if(crc32(p,512)!=u32(sector+8+i*4)){report70(5);return;}
  }
  pcm_slot=dest70;pcm_pos=0;active70=1;phase_io=PCM;tx_time=systick_get();
  ft_set_module_param(0,0x3104,pcm_slot);gui_post("Loading PCM");return;
 }
}
