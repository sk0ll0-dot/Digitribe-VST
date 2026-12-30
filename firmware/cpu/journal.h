// Fixed-slot adapter. Use two preallocated, disjoint files per project or pattern.
// io(slot,sector,data,write) returns nonzero on success. sync must flush physical media.
typedef int (*sectorIO)(unsigned,unsigned,B*,int);
typedef int (*flushIO)(unsigned);
static U sectors(unsigned kind){return 1+((kind?sizeof(Pattern):sizeof(Project))+511)/512;}
static int readSlot(unsigned slot,unsigned kind,sectorIO io){
 U n=sectors(kind);
 for(U i=0;i<n;i++)if(!io(slot,i,blob+512*i,0))return -1;
 return valid(512*n,kind);
}
static int newest(unsigned kind,sectorIO io,U *generation,int writing){
 int a=readSlot(0,kind,io);U x=rd(blob+8);
 int b=readSlot(1,kind,io);U y=rd(blob+8);
 if(writing&&(a<0||b<0))return -2;
 if(a==1&&(b!=1||(int32_t)(x-y)>0)){*generation=x;return 0;}
 if(b==1){*generation=y;return 1;}
 *generation=0;return -1;
}
int recoverSD(unsigned kind,sectorIO io){
 if(playing||kind>1)return 0;
 U g;int slot=newest(kind,io,&g,0);
 if(slot<0||readSlot(slot,kind,io)!=1)return 0;
 return load(512*sectors(kind),kind);
}
int saveSD(unsigned kind,sectorIO io,flushIO sync){
 if(playing||kind>1)return 0;
 U g;int old=newest(kind,io,&g,1);if(old==-2)return 0;
 unsigned slot=old==0?1:0;
 if(!encode(kind,g+1))return 0;
 for(unsigned i=1;i<sectors(kind);i++)if(!io(slot,i,blob+512*i,1))return 0;
 if(!sync(slot)||!io(slot,0,blob,1)||!sync(slot))return 0;
 return readSlot(slot,kind,io)==1&&rd(blob+8)==g+1;
}
