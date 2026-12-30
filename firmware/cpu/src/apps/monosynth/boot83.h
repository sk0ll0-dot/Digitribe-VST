// AGPL-3.0-or-later. Read only. Check the entire kit before opening a DSP slot.
static uint32_t sectors83[32],checks83[32];
static unsigned use83;
#if PULSE90
static int pulse90(void);
#endif
static int check83(void){
#if PULSE90
 return pulse90();
#else
 uint32_t c=kit83;
 if(!cluster_ok(c)||!block_read(first(c),sector)||memcmp(sector,"DTKIT083",8)
    ||crc32(sector,136)!=u32(sector+136))return 0;
 for(unsigned j=0;j<32;j++)checks83[j]=u32(sector+8+4*j);
 for(unsigned i=1;i<=32;i++){
   if(i%spc==0)c=fat_next(c);
   if(!cluster_ok(c))return 0;
   sectors83[i-1]=first(c)+i%spc;
   if(!block_read(sectors83[i-1],sector)||crc32(sector,512)!=checks83[i-1])return 0;
 }
 return fat_next(c)>=0x0ffffff8u;
#endif
}
