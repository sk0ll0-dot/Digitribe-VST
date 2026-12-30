// Fixed 64 take slots. Two generations of 1 header + 8 payload sectors each.
static unsigned clean72,writing72,state72,pos72,cluster72,offset72,copy72;
static const char *const result72[]={"Take saved","Stop and disarm","No DTTAKES.DGT","Bad takes file","SD read error","Empty take","Damaged take","Write failed","DSP busy or timeout","Empty PCM","Silent sample","Transfer busy","PCM loaded"};
static void end72(unsigned code){
 record62(writing72?20:21,take72+1,code,pcm_slot+1);
 phase_io=wait_io=0;gui_post(result72[code]);gui_dirty=1;
}
static void begin72(unsigned writing){
 if(phase_io||sv_phase||UP_WRITING(up_phase)||up_phase==UP_RECV){gui_post("Transfer busy");return;}
 pcm_slot=(sel+(trim65[sel]>>22))&3;writing72=writing;
 if(running||recording||sync_mode==1||!native_enabled){end72(1);return;}
 if(!svc_dsp_ready()){end72(8);return;}
 phase_io=TAKE72;state72=0;pos72=0;gui_post("Checking PCM");
 query(0x3130+pcm_slot);
}
static unsigned prep72(void){
 if(meta72&32768)return 1; // Preserve packed codes without byte-wise editing.
 unsigned n=meta72&8191,lo=0,hi=n,peak=0;
 int8_t *p=(int8_t*)stage70;
 for(unsigned i=0;i<n;i++){int v=p[i];unsigned a=v<0?-v:v;if(a>peak)peak=a;}
 if(!peak)return !clean72;
 if(clean72&1){
  int t=peak/50;
  while(lo<hi&&p[lo]>=-t&&p[lo]<=t)lo++;
  while(hi>lo&&p[hi-1]>=-t&&p[hi-1]<=t)hi--;
 }
 for(unsigned i=lo;i<hi;i++)p[i-lo]=(clean72&2)?(int)p[i]*127/(int)peak:p[i];
 n=hi-lo;memset(stage70+n,0,4096-n);
 meta72=(meta72&~8191u)|(n<64?64:n);
 return 1;
}
static void reply72(unsigned id,unsigned value){
 if(!wait_io||id!=wait_io)return;
 wait_io=0;
 if(state72==0){
  if(value==~0u){end72(8);return;}
  if(!writing72){state72=2;return;}
  if((value&8191)<64||(value&8191)>4096||(value>>13)>7){end72(9);return;}
  meta72=value;state72=1;gui_post("Reading PCM");return;
 }
 if(state72==1){
  put32(stage70+pos72,value);pos72+=4;
  if(pos72==4096){if(!prep72()){end72(10);return;}state72=2;}
 }
}
static int valid72(uint8_t *b){
 unsigned m=u32(b+16);
 return !memcmp(b,"DTREC072",8)&&u32(b+8)==take72+1&&(m&8191)>=64&&(m&8191)<=4096&&(m>>13)<=7&&
  u32(b+508)==crc32(b,508)&&u32(b+20)==crc32(b+512,4096);
}
static __attribute__((noinline)) void pump72(void){
 uint8_t *a=buffer(),*b=a+4608;
 if(wait_io){if(systick_get()-stamp>500)end72(8);return;}
 if(state72==1){query(0x5000+1024*pcm_slot+pos72/4);return;}
 if(state72==2){
  if(!card_init()){end72(4);return;}
  find_files();save_ready=0;
  if(!fs_ok||!cluster_ok(takes72)){end72(2);return;}
  cluster72=takes72;offset72=0;fat_cached=~0u;state72=3;
 }
 if(state72==3){
  for(unsigned n=0;n<64;n++){
   if(!cluster_ok(cluster72)){end72(3);return;}
   unsigned l=first(cluster72);
   if(!offset72){
    if(!block_read(l,sector)){end72(4);return;}
    if(memcmp(sector,"DTTAKE72",8)||u32(sector+508)!=crc32(sector,508)){end72(3);return;}
   }
   for(unsigned j=0;j<spc;j++){
    unsigned k=offset72+j-1-take72*18;
    if(k<18)map69[k]=l+j;
   }
   offset72+=spc;cluster72=sv_fat_next(cluster72);
   if(offset72>=1153){
    if(cluster72<0xffffff8u){end72(3);return;}
    state72=4;pos72=0;break;
   }
  }
  return;
 }
 if(state72==4){
  for(unsigned n=0;n<3;n++){
   if(!block_read(map69[pos72],a+512*pos72)){end72(4);return;}
   pos72++;
  }
  if(pos72<18)return;
  unsigned x=valid72(a),y=valid72(b);
  uint8_t *best=y&&(!x||(int32_t)(u32(b+12)-u32(a+12))>0)?b:a;
  if(!writing72){
   if(!x&&!y){
    for(unsigned i=0;i<9216;i++)if(a[i]){end72(6);return;}
    end72(5);return;
   }
   memcpy(stage70,best+512,4096);meta72=u32(best+16);
   restore72=1;pcm_pos=0;phase_io=PCM;tx_time=systick_get();
   ft_set_module_param(0,0x312a,(meta72<<2)|pcm_slot);gui_post("Loading take");return;
  }
  unsigned g=x||y?u32(best+12)+1:1;
  copy72=x&&best==a?9:0;
  memset(a,0,512);memcpy(a,"DTREC072",8);put32(a+8,take72+1);
  put32(a+12,g);put32(a+16,meta72);put32(a+20,crc32(stage70,4096));put32(a+508,crc32(a,508));
  state72=5;pos72=1;gui_post("Writing take");return;
 }
 if(!sec_put(map69[copy72+pos72],pos72?stage70+512*(pos72-1):a)){end72(7);return;}
 if(!pos72){end72(0);return;}
 pos72=(pos72+1)%9;
}
