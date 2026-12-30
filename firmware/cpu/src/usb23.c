// SPDX-License-Identifier: AGPL-3.0-or-later
// AM180x USB0 full-speed peripheral. Bench IDs only, no host mode.
#include <stdint.h>
#include "soc_AM1808.h"
typedef uint8_t u8;
typedef uint16_t u16;
extern unsigned systick_get(void);
extern void dt_usb_reset(void);
extern unsigned dt_usb_event(const u8 *,u8 *);
#define REG(a) (*(volatile unsigned *)(a))
#define B(o) (*(volatile u8 *)(SOC_USB_0_BASE+(o)))
#define H(o) (*(volatile u16 *)(SOC_USB_0_BASE+(o)))
#define CSR B(0x102)
static const u8 device[]={18,1,0x10,1,0,0,0,64,9,0x12,1,0,0x23,0,0,1,0,1};
static const u8 config[]={
 9,2,101,0,2,1,0,0xc0,1,
 9,4,0,0,0,1,1,0,0, 9,36,1,0,1,9,0,1,1,
 9,4,1,0,2,1,3,0,0, 7,36,1,0,1,65,0,
 6,36,2,1,1,0, 6,36,2,2,2,0,
 9,36,3,1,3,1,2,1,0, 9,36,3,2,4,1,1,1,0,
 9,5,1,2,64,0,0,0,0, 5,37,1,1,1,
 9,5,129,2,64,0,0,0,0, 5,37,1,1,3
};
static const u8 lang[]={4,3,9,4};
static const u8 name[]={20,3,'D',0,'i',0,'g',0,'i',0,'t',0,'r',0,'i',0,'b',0,'e',0};
static unsigned rd67,wr67;
static u8 phase,cfg,address,left,status[2];
static unsigned since;
// 60 rev3: diagnostics for Menu > Power (owner's E2S: no "Digitribe" port on Mint since 58)
unsigned dt_usb_phase,dt_usb_bus,dt_usb_setups,dt_usb_cfg,dt_usb_phyup,dt_usb_last,dt_usb_how,dt_usb_resets;
char dt_usb_hist[11]="----------";   // 60 rev6: last 10 requests, newest right: D C S dev/config/string descriptor, A address, K configuration, ? other
static unsigned addr_t;
// 60 rev3: since 58 the boot hook runs before Korg's firmware sets up the USB PHY, and this driver
// waited for that forever. If the PHY is off, start it once: 24 MHz internal clock (OSCIN, see
// PLL0 x25/2 = 300 MHz), forced device mode, VBUS comparators on. No wait loop: the poll returns
// until the PHY clock reports good.
static void phy_start(void){
 REG(SOC_SYSCFG_0_REGS+0x38)=0x83e70b13u;REG(SOC_SYSCFG_0_REGS+0x3c)=0x95a4f1e0u;   // KICK0R/KICK1R unlock
 unsigned v=REG(SOC_USB_0_PHY_REGS);
 v&=~(0x8000u|0x6000u|0x0800u|0x0600u|0x000fu);   // RESET, OTGMODE, USB0PHYCLKMUX, PHYPWRDN+OTGPWRDN, REF_FREQ
 v|=0x4000u|0x0800u|0x0040u|0x0030u|0x0002u;     // device, AUXCLK, PLLON, VBDTCTEN+SESENDEN, 24 MHz
 REG(SOC_USB_0_PHY_REGS)=v;
}
static const u8 *ptr;
static void reset(void){
 rd67=wr67=cfg=address=left=0;B(0)=0;dt_usb_reset();
}
static void endpoints(void){
 B(14)=1;
 B(0x62)=3;H(0x64)=8;B(0x63)=3;H(0x66)=16;
 B(14)=0;
 H(0x110)=64;H(0x114)=64;
 H(0x112)=0x48;H(0x116)=0x90;
 dt_usb_reset();
}
static void send0(unsigned ack){
 unsigned amount=left>64?64:left;
 left-=amount;
 while(amount--)B(0x20)=*ptr++;
 CSR=ack|2|(left?0:8);
}
static __attribute__((noinline)) void setup(void){
 u8 q[8];
 left=address=0;
 if(B(0x108)!=8)goto stall;
 for(unsigned i=0;i<8;i++)q[i]=B(0x20);
 unsigned r=q[0]*256+q[1],v=q[2]+256*q[3],index=q[4]+256*q[5],n=q[6]+256*q[7];
 dt_usb_last=r<<16|v;
 for(unsigned i=0;i<9;i++)dt_usb_hist[i]=dt_usb_hist[i+1];
 dt_usb_hist[9]=r==0x8006?(v>>8==1?'D':v>>8==2?'C':v>>8==3?'S':'d'):r==5?'A':r==9?'K':'?';
 status[0]=status[1]=0;ptr=status;
 if(r==0x8006){
  if(v==256&&!index)ptr=device;
  else if(v==512&&!index)ptr=config;
  else if(v==768&&!index)ptr=lang;
  else if(v==769&&(index==0x409||!index))ptr=name;
  else goto stall;
  left=ptr==config?sizeof config:ptr[0];
 }else if(r==5&&v<128&&!index&&!n&&!cfg){
  (void)H(2);REG(SOC_USB_0_OTG_BASE+0x28)=1u;address=v+1;addr_t=systick_get();CSR=0x48;return;   // clear EP0 flags; the status stage sets them again
 }else if(r==9&&v<=1&&!index&&!n){
  cfg=v;endpoints();CSR=0x48;return;
 }else if(r==0x8008&&!v&&!index&&n==1){ptr=&cfg;left=1;}
 else if(r==0x810a&&cfg&&index<2&&!v&&n==1)left=1;
 else if(r==0x010b&&cfg&&index<2&&!v&&!n){CSR=0x48;return;}
 else if(r==0x8000&&!v&&!index&&n==2){status[0]=1;left=2;}
 else if(r==0x8100&&cfg&&index<2&&!v&&n==2)left=2;
 else if(r==0x8200&&!v&&n==2&&(!index||index==128||(cfg&&(index==1||index==129))))left=2;
 else if(r==0x0201&&cfg&&!v&&!n&&(index==1||index==129)){
  if(index==1)B(0x116)=0x90;else B(0x112)=0x48;
  dt_usb_reset();CSR=0x48;return;
 }else goto stall;
 if(!n)goto stall;
 if(left>n)left=n;
 // 60 rev7: as Linux musb: service the SETUP packet first and wait until the controller has released
 // it (RXPKTRDY clear), only then load the reply into the shared EP0 FIFO. Rev3-6 loaded the reply while
 // the SETUP was still pending: owner's E2S, rev6 "USB hDDDADDDDDD r08" = every reply with data failed,
 // SET_ADDRESS (no data) worked.
 CSR=64;for(unsigned i=0;i<200000&&(CSR&1);i++){}
 send0(0);return;
stall: CSR=0x60;
}
static u8 q67[128][4] __attribute__((section(".dtbank")));

void usb67(unsigned status,unsigned a,unsigned b){
 if(!cfg||((wr67+1)&127)==rd67)return;
 u8 *q=q67[wr67];q[0]=status>>4;q[1]=status;q[2]=a;q[3]=b;wr67=(wr67+1)&127;
}
static void flush67(void){
 if(rd67==wr67||(B(0x112)&3))return;
 for(unsigned i=0;i<16&&rd67!=wr67;i++){
  for(unsigned j=0;j<4;j++)B(0x24)=q67[rd67][j];
  rd67=(rd67+1)&127;
 }
 B(0x112)=1;
}
static void bulk(void){
 if(!(B(0x116)&1)||(B(0x112)&3))return;
 unsigned n=H(0x118);
 if(n>64||(n&3)){B(0x116)=0x90;dt_usb_reset();return;}
 u8 e[4],reply[32];unsigned len=0;
 while(n){
  for(unsigned i=0;i<4;i++)e[i]=B(0x24);
  if(!len)len=dt_usb_event(e,reply);
  n-=4;
 }
 B(0x116)=0;
 if(len){
  for(unsigned i=0;i<len;i++)B(0x24)=reply[i];
  B(0x112)=1;
 }
}
void dt_usb_poll(void){
 if((REG(SOC_PSC_1_REGS+0x128)&1)||(REG(SOC_PSC_1_REGS+0x804)&0x103f)!=0x1003){
  phase=0;return;
 }
 unsigned phy=REG(SOC_USB_0_PHY_REGS);
 if((phy&0x8600)||(phy&0x6000)==0x2000||(phy&0x6000)==0x6000){
  if(!dt_usb_phyup){dt_usb_phyup=1;phy_start();}
  phase=0;return;
 }
 if(!(phy&0x20000)){phase=0;return;}
 if(!dt_usb_phyup)dt_usb_phyup=2;   // 2: found running, 1: started here
 unsigned bus=B(0x60);dt_usb_bus=bus;dt_usb_phase=phase;dt_usb_cfg=cfg;
 if(bus&4){phase=0;return;}
 if((bus&0x98)!=0x98){if(phase)B(1)=0;phase=0;return;}
 if(!phase){
  // 60 rev5: EP0 and bus-reset flags enabled in the core (MUSB only sets INTRTX/INTRUSB bits that are
  // enabled; rev4 waited for an EP0 flag that could never appear: owner's E2S "last 00050008", c0).
  // The TI wrapper's CPU interrupt stays masked (no AINTC route in Freetribe): flags are polled.
  REG(SOC_USB_0_OTG_BASE+0x34)=0xffffffffu;   // INTMSKCLRR: no USB interrupt to the CPU
  B(1)=0;B(11)=4;H(6)=1;H(8)=0;reset();
#ifdef USB_PROBE
  // No SysTick or interrupts. Conservative disconnect delay at 300 MHz.
  for(unsigned i=0;i<16000000;i++)__asm__ volatile("nop");
#else
  since=systick_get();
#endif
  phase=1;return;
 }
 if(phase==1){
#ifndef USB_PROBE
  if(systick_get()-since<30)return;
#endif
  B(1)=0x40;phase=2;return;
 }
 // 60 rev6: bus reset also from the TI wrapper's raw flag (INTSRCR bit 16+2). Owner's E2S, rev5: the
 // address was taken on the wrapper flag (a2), never the core one, so core INTRTX/INTRUSB reads show
 // nothing here and a host reset went unseen (stale EP0 state into the next try).
 if((B(10)&4)||(REG(SOC_USB_0_OTG_BASE+0x20)&(1u<<18))){
  REG(SOC_USB_0_OTG_BASE+0x28)=(1u<<18)|1u;if(dt_usb_resets<255)dt_usb_resets++;reset();return;
 }
 u8 c=CSR;
 if(c&16){CSR=128;left=address=0;return;}
 if(c&4){CSR=0;left=address=0;return;}
 if(c&2)return;
 // 60 rev4: take the new address only after the status stage at the old address is done (EP0 flag in
 // INTRTX, as Linux musb does). Rev3 switched on the next poll: the host's status IN went unanswered,
 // 7 tries x 2 setups = owner's "s0E", never configured.
 // 60 rev5: whichever comes first: core EP0 flag (1), wrapper raw EP0 flag (2), 2 ms after DATAEND (3).
 // The USB spec gives the device 2 ms after the status stage before the host uses the new address.
 if(address){
  unsigned how=(H(2)&1)?1:(REG(SOC_USB_0_OTG_BASE+0x20)&1)?2:(systick_get()-addr_t>=2)?3:0;
  if(!how)return;
  REG(SOC_USB_0_OTG_BASE+0x28)=1u;B(0)=address-1;address=0;dt_usb_how=how;
 }
 if(c&1){dt_usb_setups++;setup();}
 else if(left)send0(0);
 else if(cfg){bulk();flush67();}else rd67=wr67=0;
}
