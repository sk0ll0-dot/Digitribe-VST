// Fixed 64-slot library. Each copy is a 66-sector DGP2 pattern.
// Commit the inactive copy's header only after verifying all payload sectors.
static uint32_t map69[132] __attribute__((section(".dtbank")));
static unsigned slot69,write69,copy69,pos69,cluster69,offset69,best69,bad69,pass69;
static uint32_t gen69;
static void done69(unsigned code){
 static const char *const msg[]={"Pattern loaded","Pattern saved","No DT128P.DGT","Library chain","Library read fail","Empty pattern","Bad pattern CRC","Write failed","Pattern invalid","Older copy loaded","Bad library ID","Stop first","Library busy","Parts locked"};
 record62(write69?18:17,slot69+1,code,info66(0));sv_phase=0;
 gui_post(msg[code]);gui_dirty=1;
}
static void begin69(unsigned writing){
 if(sv_phase)return;
 write69=writing;
 if(running||recording||sync_mode==1||!native_enabled){done69(11);return;}
 if(phase_io||UP_WRITING(up_phase)||up_phase==UP_RECV){done69(12);return;}
 if(!writing&&lock_mask){done69(13);return;}
 if(!card_init()){done69(4);return;}
 find_files();save_ready=0;
 if(!fs_ok||!pattern_cluster69){done69(2);return;}
 cluster69=pattern_cluster69;fat_cached=~0u;
 offset69=copy69=pos69=bad69=pass69=0;best69=2;gen69=0;
 sv_phase=4;gui_post("Pattern busy");
}
static void pump69(void){
 uint8_t *b=buffer();
 if(!pass69){
  for(unsigned n=0;n<64;n++){
   if(!cluster_ok(cluster69)){done69(3);return;}
   unsigned l=first(cluster69),base=1+slot69*132;
   if(!offset69){
    if(!block_read(l,sector)){done69(4);return;}
    if(memcmp(sector,"DTPAT128",8)){done69(10);return;}
   }
   for(unsigned j=0;j<spc;j++){
    unsigned k=offset69+j-base;
    if(k<132)map69[k]=l+j;
   }
   offset69+=spc;cluster69=sv_fat_next(cluster69);
   if(offset69>=PAT_SECTORS69){
    if(cluster69<0xffffff8u){done69(3);return;}
    pass69=1;break;
   }
  }
  return;
 }
 for(unsigned i=0;i<4;i++){
  unsigned k=66*copy69+pos69;
  if(pass69==3){
   if(!sec_put(map69[k],b+512*pos69)){done69(7);return;}
   if(!pos69){done69(1);return;}
   pos69=(pos69+1)%66;continue;
  }
  if(!block_read(map69[k],b+512*pos69)){done69(4);return;}
  if(++pos69<66)continue;
  pos69=0;
  if(pass69==2){
   if(!load(66*512,1)){done69(8);return;}
   edit66(13,0);native_set_page(0);done69(bad69?9:0);return;
  }
  if(valid(66*512,1)){
   uint32_t g=u32(b+8);
   if(best69==2||(int32_t)(g-gen69)>0){best69=copy69;gen69=g;}
  }else{
   for(unsigned j=0;j<66*512;j++)if(b[j]){bad69=1;break;}
  }
  if(!copy69){copy69=1;continue;}
  if(write69){
   if(encode(1,gen69+1)!=66*512){done69(8);return;}
   copy69=best69==0?1:0;pass69=3;pos69=1;
  }else{
   if(best69==2){done69(bad69?6:5);return;}
   copy69=best69;pass69=2;
  }
 }
}
