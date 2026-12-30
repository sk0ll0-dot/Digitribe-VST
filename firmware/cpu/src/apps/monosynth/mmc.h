/* VST: SD card driver replaced by "no card". The original pokes the AM1808's
   MMC registers at fixed addresses, which crashes on a PC. Every function the
   app calls is still here and fails, so card menus answer "No SD card". */
#include <stdint.h>
#ifndef DT_CARD_WRITE
#define DT_CARD_WRITE 0
#endif
static unsigned reason,detail;   // why the last card access failed
static uint32_t rca;             // card address, used by save53.h
static unsigned wr_mode;         // write method, used by save53.h
static int sd_cmd(unsigned cmd,uint32_t arg,uint32_t *response,uint8_t *buf){
 (void)cmd;(void)arg;(void)buf;*response=0;return 0;
}
static void sd_reset(void){}
static int card_init(void){return 0;}
static int block_read(uint32_t l,uint8_t *p){(void)l;(void)p;return 0;}
static int block_write(uint32_t l,uint8_t *p){(void)l;(void)p;return 0;}
