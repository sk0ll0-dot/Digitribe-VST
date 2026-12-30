// SPDX-License-Identifier: AGPL-3.0-or-later
#include "selector.h"
extern volatile unsigned dt_dsp_seen,dt_spi_fault;
volatile unsigned dt_ack,dt_version,dt_lcd,dt_slow;
unsigned dt_due(unsigned elapsed,unsigned loops){return elapsed>=8000u || loops>=16000000u;}
unsigned dt_saved;
static unsigned next=1;
void dt_checkpoint(unsigned slot){
 if(slot!=next||PASSAGE[0]!=KEY||PASSAGE[1]!=~PASSAGE[2])return;
 unsigned lba;
 if(!select_boot(&lba)||!lba||lba!=PASSAGE[1]||
   !save_log(lba,slot,slot==1?"BOARD RETURNED PINMUX10":slot==2?"PANEL RETURNED MDSTAT":(dt_spi_fault?"SPI FAULT":dt_slow&&dt_dsp_seen?(dt_ack?(dt_lcd?"NO64 ACK LCD":"NO64 ACK"):(dt_lcd?"NO64 LCD":"NO64 NONE")):dt_slow?(dt_ack?(dt_lcd?"WAIT ACK LCD":"WAIT ACK"):(dt_lcd?"WAIT LCD":"WAIT NONE")):(dt_ack?(dt_lcd?"READY ACK LCD":"READY ACK"):(dt_lcd?"READY LCD":"READY NONE"))),
   slot==1?DTREG(SOC_SYSCFG_0_REGS+0x148):slot==2?DTREG(SOC_PSC_0_REGS+0x814):dt_spi_fault?dt_spi_fault:dt_version)){
  PASSAGE[0]=0;return;
 }
 dt_saved=slot+1;
 if(++next==4)PASSAGE[0]=0;
}
