// Fixed RAM flight recorder. Main-loop events only. No SD writes or raw project bytes.
typedef struct { uint32_t ms; uint8_t event,slot,code,detail; } log62_t;
static log62_t events62[64] __attribute__((section(".dtbank")));
static log62_t export62[64] __attribute__((section(".dtbank")));
static unsigned total62, count62, token62, load_error62;
extern unsigned pattern62(void);
static __attribute__((noinline)) void record62(unsigned event,unsigned slot,unsigned code,unsigned arg){
    log62_t *e=&events62[total62&63];
    e->ms=systick_get(); e->event=event; e->slot=slot; e->code=code; e->detail=arg;
    total62++;
}
void trace76(unsigned target,unsigned state,unsigned previous){record62(23,target,state,previous);}
static __attribute__((noinline)) unsigned error62(const char *s){
    static const char *const labels[]={0,"Stop first","Card not ready","Slot empty","Slot damaged",
      "No SD card","SD not readable (FAT32?)","No DT128S.DGT","DT128S fragmented","SD read error","Project invalid"};
    if(!s)return 0;
    for(unsigned i=1;i<sizeof labels/sizeof *labels;i++)if(!strcmp(s,labels[i]))return i;
    return 255;
}
