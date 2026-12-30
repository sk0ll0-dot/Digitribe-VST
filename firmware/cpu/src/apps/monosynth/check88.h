// Read-only tests. Run SD work on the main loop, never inside a panel callback.
static unsigned stamp88;
static void check88(void){
 extern unsigned dt_usb_cfg;
 extern volatile unsigned dt_spi_fault;
 if(test88==1){
    if(running||recording||phase_io||sv_phase||UP_WRITING(up_phase)||up_phase==UP_RECV){
        test88=0;gui_post("Stop & disarm");view=V_HOME;gui_dirty=1;return;
    }
    bad88=0;pcm88=256;
    record62(24,0,0,pattern62()+1);
    const char *err=save_scan();
    unsigned damaged=0,used=0;
    if(!err)for(unsigned i=0;i<16;i++){
        if(slot_state[i]==2)damaged++;
        if(slot_state[i]==1)used++;
    }
    if(err||damaged)bad88|=1;
    record62(24,1,err?error62(err):damaged?4:0,err?0:damaged?damaged:used);
    unsigned kit=err?3:(!PULSE90&&!kit83)?2:check83()?0:1;
    kit_result89=kit;
    if(kit==1||kit==3)bad88|=2;
    record62(24,2,kit,kit?0:32);
    unsigned invalid=0;
    for(unsigned i=0;i<16;i++)
        if(pp[i][P_ENGINE]>=E_COUNT||pp[i][P_IFX]>=IFX_N||pp[i][P_IFXON]>1||
           lfo[i][LF_DEST]>=LFO_DESTS||lfo[i][LF_WAVE]>=LFO_WAVES)invalid++;
    if(invalid)bad88|=4;
    record62(24,3,!!invalid,invalid);
    record62(24,4,!dt_usb_cfg,!!dt_usb_cfg);
    if(dt_spi_fault)bad88|=8;
    record62(24,5,!!dt_spi_fault,dt_spi_fault);
    stamp88=systick_get();test88=2;
    ft_get_module_param(0,0x3104);
 }
 if(test88==2&&(pcm88!=256||systick_get()-stamp88>=1200)){
    if(pcm88==256||!svc_dsp_ready())bad88|=16;
    record62(24,6,!!(bad88&16),pcm88&15);
    record62(24,7,bad88,0);
    test88=3;gui_dirty=1;
 }
}
