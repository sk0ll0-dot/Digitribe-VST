// AGPL-3.0-or-later. FAT32 subset for two fixed, preallocated files.
// The first sector identifies the file. Only the six payload sectors change.
#include <stdint.h>
#include <string.h>
static uint8_t sector[512];
static uint8_t project[3072] __attribute__((section(".dtbank")));   // 56: DDR (zeroed by native_init before any card access)
static uint32_t locations[2][7],fat,data_base,clusters,spc;
static uint16_t u16(const uint8_t *p){return p[0]|(p[1]<<8);}
static uint32_t u32(const uint8_t *p){return u16(p)|((uint32_t)u16(p+2)<<16);}
static uint32_t crc32(const uint8_t *p,unsigned n){
 uint32_t c=~0u;
 while(n--){c^=*p++;for(int i=0;i<8;i++)c=(c>>1)^((c&1)?0xedb88320u:0);}
 return ~c;
}
static int cluster_ok(uint32_t c){return c>=2 && c-2<clusters;}
static uint32_t first(uint32_t c){return data_base+(c-2)*spc;}
static uint32_t fat_next(uint32_t c){
 if(!cluster_ok(c)||!block_read(fat+c/128,sector))return 0;
 return u32(sector+4*(c%128))&0x0fffffffu;
}
static unsigned kit83;
static unsigned sample_cluster[4];
#define PAT_SECTORS69 (1u+64u*132u)
static uint32_t bank70,takes72,root74,ro74;
static uint32_t pattern_cluster69;
static uint32_t save_cluster;   // DT128S.DGT first cluster (53)
static uint32_t app_cluster,app_bytes;   // DGTAPP.BIN (55, USB update)
static uint32_t ext_cluster,ext_bytes;   // DGTEXT.BIN (60, DSP image A/B)
static unsigned fs_ok,mirror91,off94,dup94;
static uint32_t dir94,fsi94;   // 94: free root entry (sector, offset) and FSInfo sector
static uint32_t volume_crc;
static int find_files(void){
 kit83=0;
 memset(sample_cluster,0,sizeof(sample_cluster));
 takes72=bank70=pattern_cluster69=save_cluster=0;fs_ok=0;dir94=dup94=0;app_cluster=0;app_bytes=0;ext_cluster=0;ext_bytes=0;
 uint32_t base=0,limit=~0u,start[2]={0},root,total,size,reserved;
 static uint32_t dirs[32] __attribute__((section(".dtbank"))); // Shared SD scratch, only entries below n are read.
 unsigned copies,n=0,done=0;
 if(!block_read(0,sector)||u16(sector+510)!=0xaa55)return 0;
 if(u16(sector+11)!=512||!sector[13]||u16(sector+17)||!u32(sector+36)){
   if(sector[450]!=11&&sector[450]!=12)return 0;
   base=u32(sector+454);limit=u32(sector+458);
   if(!base||!limit||base>~0u-limit||!block_read(base,sector))return 0;
 }
 total=u32(sector+32);size=u32(sector+36);spc=sector[13];
 reserved=u16(sector+14);copies=sector[16];root74=root=u32(sector+44);ro74=0;
 if(u16(sector+510)!=0xaa55||u16(sector+11)!=512||u16(sector+17)||u16(sector+22)||
    !reserved||!total||total>limit||!size||!spc||spc>128||(spc&(spc-1))||
    (copies!=1&&copies!=2)||size>(total-1)/copies||reserved>=total-size*copies||
    (u16(sector+40)&128))return 0;
 volume_crc=crc32(sector,512);fsi94=base+u16(sector+48);
 mirror91=copies==2?size:0;fat=base+reserved;data_base=fat+size*copies;
 clusters=(total-reserved-size*copies)/spc;
 if(clusters<65525||clusters>0x0fffffed||size<(clusters+129)/128)return 0;
 while(!done){
   if(!cluster_ok(root)||n==32)return 0;
   for(unsigned k=0;k<n;k++)if(dirs[k]==root)return 0;
   dirs[n++]=root;
   for(unsigned j=0;j<spc&&!done;j++){
     if(!block_read(first(root)+j,sector))return 0;
     for(unsigned k=0;k<512;k+=32){
       uint8_t *e=sector+k;
       if(!*e){if(k<480&&!e[32]){dir94=first(root)+j;off94=k;}done=1;break;}
       if(!memcmp(e,"DT128S  DGT",11))dup94=1;   // 95: also a folder or label with that name
       if(*e==229||e[11]&0x18)continue;
       if(!memcmp(e,"DTKIT   DGT",11))kit83=(!kit83&&u32(e+28)==33*512)?((uint32_t)u16(e+20)<<16)|u16(e+26):1;
       if(!memcmp(e,"DTTAKES DGT",11)&&u32(e+28)==1153u*512u){
         if(takes72)return 0;
         takes72=((uint32_t)u16(e+20)<<16)|u16(e+26);
         if(e[11]&1)takes72=0xffffffffu;
       }
       if(!memcmp(e,"DTSAMPLEDGT",11)&&u32(e+28)==2305u*512u){
         if(bank70)return 0;
         ro74=e[11]&1;
         bank70=((uint32_t)u16(e+20)<<16)|u16(e+26);
       }
       if(!memcmp(e,"DT128P  DGT",11)&&!(e[11]&1)&&u32(e+28)==512u*PAT_SECTORS69){
         if(pattern_cluster69)return 0;
         pattern_cluster69=((uint32_t)u16(e+20)<<16)|u16(e+26);
       }
       if(!memcmp(e,"DT128S  DGT",11)&&!(e[11]&1)&&u32(e+28)==SAVE_BYTES)
         save_cluster=((uint32_t)u16(e+20)<<16)|u16(e+26);
       if(!memcmp(e,"DGTAPP  BIN",11)){
         if(app_cluster||(e[11]&1))return 0;
         app_cluster=((uint32_t)u16(e+20)<<16)|u16(e+26);app_bytes=u32(e+28);}
       if(!memcmp(e,"DGTEXT  BIN",11)){
         if(ext_cluster||(e[11]&1))return 0;
         ext_cluster=((uint32_t)u16(e+20)<<16)|u16(e+26);ext_bytes=u32(e+28);}
       if(!memcmp(e,"DTSLOT0",7)&&e[7]>='1'&&e[7]<='4'&&!memcmp(e+8,"PCM",3)&&u32(e+28)==4608)
         sample_cluster[e[7]-'1']=((uint32_t)u16(e+20)<<16)|u16(e+26);
       for(unsigned i=0;i<2;i++){
         if(memcmp(e,i?"DTRIBE_BDGT":"DTRIBE_ADGT",11))continue;
         if(start[i]||u32(e+28)!=3584||(e[11]&1))return 0;
         start[i]=((uint32_t)u16(e+20)<<16)|u16(e+26);
       }
     }
   }
   if(!done){root=fat_next(root);if(root>=0x0ffffff8u)done=1;}
 }
 fs_ok=1;
 for(unsigned i=0;i<2;i++){
   uint32_t c=start[i];
   for(unsigned j=0;j<7;j++){
     if(j&&j%spc==0)c=fat_next(c);
     if(!cluster_ok(c))return 0;
     for(unsigned k=0;k<n;k++)if(c==dirs[k])return 0;
     uint32_t l=first(c)+j%spc;
     for(unsigned k=0;k<7*i+j;k++)if(locations[k/7][k%7]==l)return 0;
     locations[i][j]=l;
   }
   if(fat_next(c)<0x0ffffff8u||!block_read(locations[i][0],sector)||
      memcmp(sector,i?"DIGITRIBE_B_V1":"DIGITRIBE_A_V1",14))return 0;
 }
 return 1;
}
// Include data and geometry. Do not overwrite the DSP snapshot in project[].
static int media_stamp(uint32_t *value){
 uint32_t h=volume_crc^crc32((const uint8_t *)locations,sizeof(locations));
 for(unsigned i=0;i<2;i++)for(unsigned j=0;j<7;j++){
   if(!block_read(locations[i][j],sector))return 0;
   h=((h<<5)|(h>>27))^crc32(sector,512);
 }
 *value=h;
 return 1;
}
static int intact(void){
 return (!memcmp(project,"DGT4",4)||!memcmp(project,"DGT3",4)||!memcmp(project,"DGT2",4)||!memcmp(project,"DGT1",4))&&
        crc32(project,3068)==u32(project+3068);
}
static int read_slot(unsigned i){
 for(unsigned j=0;j<6;j++)if(!block_read(locations[i][j+1],project+512*j))return -2;
 return intact()?u16(project+4):-1;
}
static int latest_slot(void){
 int a=read_slot(0),b=read_slot(1);
 if(a==-2||b==-2)return -2;
 if(a<0)return b<0?-1:1;
 return b>=0&&a!=b&&(uint16_t)(b-a)<32768;
}
static int write_slot(unsigned i){
 if(i>1||!intact())return 0;
 // Write the CRC-containing sector last. Never update FAT or directories.
 for(unsigned j=0;j<6;j++){
   uint32_t l=locations[i][j+1];
   if(!block_write(l,project+512*j)||!block_read(l,sector)||memcmp(sector,project+512*j,512))return 0;
 }
 return 1;
}
