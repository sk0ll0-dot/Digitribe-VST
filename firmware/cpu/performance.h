// One transport for host and ARM. Called on sequencer thread only.
typedef struct {U mask;B pattern;} Scene;
static Scene scenes[16];
static B mode=2,current=255;
static U overrideMask;
unsigned modeGet(void){return mode;}
unsigned chainIndex(void){return chainAt;}
unsigned sceneNow(void){return current;}
unsigned sceneNext(void){return waiting;}
unsigned muteMask(void){
 if(mode==1&&current<16)return overrideMask;
 U m=0;for(int i=0;i<16;i++)m|=(U)cur()->p[i].mute<<i;return m;
}
void mixerMask(U m){if(mode==1&&current<16)overrideMask=m&65535;}
void modeSet(unsigned m){
 if(playing||m>2)return;
 mode=m;current=waiting=255;queue=255;chainAt=0;
}
int sceneSet(unsigned n,unsigned p,U mask){
 if(n>=16||p>=8||mask>65535)return 0;
 scenes[n].pattern=p;scenes[n].mask=mask;return 1;
}
static void recallScene(B id){
 activate(scenes[id].pattern);current=id;waiting=255;overrideMask=scenes[id].mask;
}
void sceneLaunch(unsigned n){
 if(n>=16||mode!=1)return;
 if(playing){if(queue<8&&waiting==255)TRACE76(queue,2);waiting=n;queue=scenes[n].pattern;}
 else recallScene(n);
}
