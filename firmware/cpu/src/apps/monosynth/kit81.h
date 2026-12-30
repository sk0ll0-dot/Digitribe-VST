// The same 64-unit regions are used by Studio and the existing trim engine.
static unsigned region81(unsigned p,unsigned hit){
    static const unsigned char bank[]={0,0,1,1,2,2,2,3,3,3};
    static const unsigned char lo[]={0,32,0,32,0,21,42,0,21,42};
    static const unsigned char hi[]={32,64,32,64,21,42,64,21,42,64};
    if(!hit)return 0;
    unsigned i=hit-1;
    return lo[i]|((64u-hi[i])<<6)|(((bank[i]-p)&3u)<<22);
}
static unsigned hit81(unsigned p){
    if(pp[p][P_ENGINE]==E_SAMPLE)
        for(unsigned n=1;n<=10;n++)if(trim65[p]==region81(p,n))return n;
    return 0;
}
static void assign81(unsigned p,unsigned hit){
    if(hit)part_set(p,P_ENGINE,E_SAMPLE);
    trim65[p]=region81(p,hit);
    send65(p);gui_dirty=1;
}
