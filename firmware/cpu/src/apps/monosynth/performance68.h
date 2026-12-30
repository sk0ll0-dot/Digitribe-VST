extern unsigned groove68(unsigned,int,unsigned *);
extern void break68(unsigned);
static unsigned curve68,kick68,rescue68,when68,lastRead68,blend68,stored68,groups68[2],valid68;
static uint8_t scenes68[2][16][6] __attribute__((section(".dtbank")));
static const uint8_t keys68[]={P_LEVEL,P_PAN,P_TONE,P_RES,P_DECAY,P_SEND};
static void show68(unsigned i,char *out){
 static const char *const curves[]={"Soft","Medium","Hard","Sine fold"};
 if(i<3){
  unsigned v=groove68(i,0,0);
  if(!i&&!v)strcpy(out,"Global");else number(out,v-(!i));
 }else if(i==8)number(out,blend68);
 else if(i==11)strcpy(out,"Turn");
 else if(i==12)strcpy(out,kick68?"On":"Off");
 else if(i==13)strcpy(out,curves[curve68]);
 else if(i==14)strcpy(out,rescue68?"Slot 16":"Off");
 else if(i==9||i==10)strcpy(out,"Set/Use");
 else strcpy(out,"SHIFT");
}
static void adjust68(unsigned i,int d){
 unsigned notes[15],p,j,m=0;
 if(i<6){
  if(part_locked(sel))return;
  if(i>=3){
   if(running){gui_post("Stop first");return;}
   if(!g_shift_held){gui_post("Hold SHIFT");return;}
   for(j=0;j<15;j++){unsigned n=pitch63(j);while(n>108)n-=12;notes[j]=n;}
  }
  groove68(i,d,notes);
  if(i>=3)gui_post("Generated");
 }else if(i==6||i==7){
  if(!g_shift_held){gui_post("Hold SHIFT");return;}
  for(p=0;p<16;p++)for(j=0;j<6;j++)scenes68[i-6][p][j]=pp[p][keys68[j]];
  stored68|=1u<<(i-6);gui_post("Mix captured");
 }else if(i==8){
  if(stored68!=3){gui_post("Capture A and B");return;}
  if(pq_head!=pq_tail){gui_post("Wait for mix");return;}
  int v=(int)blend68+d*5;blend68=v<0?0:v>100?100:v;
  for(p=0;p<16;p++)if(!(lock_mask&(1u<<p)))for(j=0;j<6;j++){
   unsigned x=(scenes68[0][p][j]*(100-blend68)+scenes68[1][p][j]*blend68+50)/100;
   pp[p][keys68[j]]=x;part_queue(p,keys68[j],x);
  }
 }else if(i==9||i==10){
  j=i-9;
  for(p=0;p<16;p++)m|=native_muted(p)<<p;
  if(g_shift_held){groups68[j]=m;valid68|=1u<<j;gui_post("Mutes stored");}
  else if(valid68&(1u<<j)){for(p=0;p<16;p++)if(((groups68[j]^m)>>p)&1)native_mute(p);}
  else gui_post("SHIFT to store");
 }else if(i==11){
  for(p=0;p<16;p++)if(pp[p][P_ENGINE]==E_KICK||pp[p][P_ENGINE]==E_TEK||pp[p][P_ENGINE]==E_BASS)m|=1u<<p;
  if(running&&native_enabled){break68(m);gui_post("Drop 1 bar");}else gui_post("Start ARM seq");
 }else if(i==12)kick68^=1;
 else if(i==13){curve68=(curve68+d)&3;ft_set_module_param(0,0x3129,curve68);}
 else if(i==14){
  if(!g_shift_held){gui_post("SHIFT: slot 16");return;}
  rescue68^=1;when68=systick_get();gui_post(rescue68?"Rescue 16 armed":"Rescue off");
 }
 gui_dirty=1;
}
static void rescue_task68(void){
 if(!rescue68||!native_enabled||running||recording||view!=V_HOME||sv_phase||phase_io||up_phase||sync_mode==1)return;
 unsigned now=systick_get();
 if(now-when68<180000||now-lastRead68<10000)return;
 when68=now;
 const char *err=save_scan();
 if(!err){
  if(!block_read(save_lba(15*SLOT_SECTORS),sector))err="SD read error";
  else if(!head_ok(sector)||memcmp(sector+272,"RSC68",5)){
   for(unsigned j=0;j<512;j++)if(sector[j]){err="Slot 16 occupied";break;}
  }
 }
 if(!err)err=save_begin(15);
 if(err){rescue68=0;gui_post(err);return;}
 memcpy(save_hdr+272,"RSC68",5);put32(save_hdr+508,crc32(save_hdr,508));gui_post("Rescue slot 16");
}
