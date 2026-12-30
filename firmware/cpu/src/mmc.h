// Experimental MMCSD0 PIO, SDHC, 1-bit bus. No power or pin remapping.
// Reject unconfigured pins. Writes require explicit bench build.
#include "hw_mmcsd.h"
#include "soc_AM1808.h"
#define DTREG(a) (*(volatile uint32_t *)(a))
#define SDREG(x) DTREG(SOC_MMCSD_0_REGS+MMCSD_##x)
#ifndef DT_CARD_WRITE
#define DT_CARD_WRITE 0
#endif
static uint32_t rca,budget;
static int sd_cmd(unsigned cmd,uint32_t arg,uint32_t *response,uint8_t *buf){
 if(!budget)return 0;
 unsigned pos=0,wr=(cmd&63)==24,seen=0;
 (void)SDREG(MMCST0);
 if(buf){
   SDREG(MMCBLEN)=512;SDREG(MMCNBLK)=1;
   SDREG(MMCFIFOCTL)=wr?7:1;SDREG(MMCFIFOCTL)=wr?6:0;
   if(wr)for(;pos<32;pos+=4){uint32_t w;memcpy(&w,buf+pos,4);SDREG(MMCDXR)=w;}
 }
 SDREG(MMCARGHL)=arg;SDREG(MMCCMD)=cmd|0x80;
 for(unsigned timeout=0;timeout<2000000;timeout++){
   if(!budget)return 0;
   --budget;
   unsigned st=SDREG(MMCST0);seen|=st;
   if(st&0xf8)return 0;
   // After first data-ready, check live FIFO empty before each word.
   // A threshold interrupt need not recur while data remains queued.
   if(buf && !wr && pos<512 && (seen&MMCSD_MMCST0_DRRDY)){
     while(pos<512 && !(SDREG(MMCST1)&MMCSD_MMCST1_FIFOEMP)){
       uint32_t v=SDREG(MMCDRR);
       memcpy(buf+pos,&v,4);
       pos+=4;
     }
   }
   if(buf && wr && pos<512 && (st&512)){
     for(unsigned k=0;k<8;k++,pos+=4){
       uint32_t v;
       if(wr){memcpy(&v,buf+pos,4);SDREG(MMCDXR)=v;}
       else {v=SDREG(MMCDRR);memcpy(buf+pos,&v,4);}
     }
   }
   if((seen&4)&&(!buf||((seen&1)&&pos==512))&&(!(cmd&256)||(seen&2))){
     *response=SDREG(MMCRSP67);return 1;
   }
 }
 return 0;
}
static int card_init(void){
 budget=16000000;
 // PSC0 module 5 (MMCSD0). Avoid controller access during transitions or clock gating.
 if(DTREG(SOC_PSC_0_REGS+0x128)&1u)return 0;
 if((DTREG(SOC_PSC_0_REGS+0x814)&0x103fu)!=0x1003u)return 0;
 uint32_t r;
 if((DTREG(SOC_SYSCFG_0_REGS+0x148)&0xfff)!=0x222)return 0;
 SDREG(MMCCTL)=3;SDREG(MMCIM)=0;SDREG(MMCCLK)=255;
 SDREG(MMCTOR)=8191;SDREG(MMCTOD)=65535;SDREG(MMCCTL)=0;SDREG(MMCCLK)=511;
 if(!sd_cmd(0x4000,0,&r,0)||!sd_cmd(0x208,0x1aa,&r,0)||(r&4095)!=0x1aa)return 0;
 for(unsigned k=0;k<1024;k++){
   if(!sd_cmd(0x237,0,&r,0)||!(r&32)||!sd_cmd(0x629,0x40ff8000,&r,0))return 0;
   if(r&0x80000000u)break;
 }
 if((r>>30)!=3||!sd_cmd(0x402,0,&r,0)||!sd_cmd(0x203,0,&r,0))return 0;
 rca=r&0xffff0000u;
 return rca&&sd_cmd(0x307,rca,&r,0)&&!(r&0xfdffe008u);
}
static int block_read(uint32_t l,uint8_t *p){
 uint32_t r;
 return sd_cmd(0x2211,l,&r,p)&&!(r&0xfdffe008u);
}
static int block_write(uint32_t l,uint8_t *p){
 uint32_t r;
 if(!sd_cmd(0x2a18,l,&r,p)||(r&0xfdffe008u))return 0;
 for(unsigned i=0;i<1024;i++){
   if(!sd_cmd(0x20d,rca,&r,0)||(r&0xfdffe008u))return 0;
   if((r&0x1f00)==0x900)return 1;
 }
 return 0;
}
