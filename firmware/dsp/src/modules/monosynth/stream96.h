// Experimental single-producer FIFO. Both calls run on the DSP main thread.
// 256 mono PCM16 samples at 12 kHz. No allocation, waiting or SD reads here.
static int16_t fifo96[256] __attribute__((section(".dtpool"),aligned(4)));
static unsigned wr96,rd96,end96,run96,phase96,gaps96,rejected96;
static int sample96;
static __attribute__((noinline)) void reset96(void){
 wr96=rd96=end96=run96=phase96=rejected96=gaps96=0;sample96=0;
}
static unsigned queued96(void){return wr96-rd96;}
static int push96(int x){
 if(end96||queued96()>=256)return 0;
 fifo96[wr96++&255]=(int16_t)x;
 return 1;
}
static __attribute__((noinline)) int next96(void){
 if(!run96){
  if(queued96()<192&&(!end96||!queued96()))return 0;
  run96=1;
 }
 if(!phase96){
  if(!queued96()){run96=0;if(!end96)gaps96++;return 0;}
  sample96=fifo96[rd96++&255];
 }
 int dst=queued96()?fifo96[rd96&255]:0;
 int y=sample96+((dst-sample96)*(int)phase96)/4;
 phase96=(phase96+1)&3;
 return y;
}
