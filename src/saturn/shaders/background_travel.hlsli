static const uint SAGAT_BACKGROUND=2u;
static const uint BLANKA_BACKGROUNDS=4u;
static const uint CAVE_BACKGROUNDS=10u;
static const uint STAGE_SKY_GAPS=5u;
static const uint T_HAWK_CLOUDS=6u;
static const uint DHALSIM_TEMPLE=7u;
static const uint VEGA_FAR_PLANE=8u;
static const uint SODOM_DISTANT_DECORATION=9u;
static const int T_HAWK_CLOUD_STEP=227;
static const int DHALSIM_TEMPLE_STEP=214;
static const int VEGA_FAR_STEP=254;

int background_travel_y(int layer,int screeny)
{
    if(layer==2&&regs[256]==512u&&regs[793]==CAVE_BACKGROUNDS)
        return 192+(screeny-192)*238/256;
    if(layer==1&&regs[256]==512u&&regs[793]==T_HAWK_CLOUDS)
        return 160+(screeny-160)*T_HAWK_CLOUD_STEP/256;
    if(layer==2&&regs[256]==512u&&regs[793]==DHALSIM_TEMPLE)
        return 176+(screeny-176)*DHALSIM_TEMPLE_STEP/256;
    if(layer==1&&regs[256]==512u&&regs[793]==VEGA_FAR_PLANE)
        return 160+(screeny-160)*VEGA_FAR_STEP/256;
    return screeny;
}

int fitted_background_x(int layer,int scrollfx,int screenx,int step)
{
    uint slot=794u+uint(layer-1)*2u;
    int start=int(regs[slot]&65535u),end=int(regs[slot]>>16);
    int lo=int(regs[slot+1u]&65535u)*256,hi=int(regs[slot+1u]>>16)*256;
    int motion=clamp(scrollfx-lo,0,hi-lo)*(end-start)/max(1,hi-lo);
    return (start+motion)*256+(screenx+int(regs[784]))*step;
}

// A background camera has a smaller travel budget in the wider viewport.
// Fit its original scroll interval to that budget with one affine mapping.
// Player/world coordinates, vertical sampling and the interior dot stride stay
// unchanged. Finite distant layers have independent coverage budgets.
int background_travel_x(int n,int scrollfx,int screenx,int nativefx)
{
    if(regs[256]!=512u||n<1||n>3||regs[793]==STAGE_SKY_GAPS)return nativefx;
    if(n==1&&regs[793]==T_HAWK_CLOUDS)return fitted_background_x(n,scrollfx,screenx,T_HAWK_CLOUD_STEP);
    if(n==2&&regs[793]==DHALSIM_TEMPLE)return fitted_background_x(n,scrollfx,screenx,DHALSIM_TEMPLE_STEP);
    if(n==1&&regs[793]==VEGA_FAR_PLANE)return fitted_background_x(n,scrollfx,screenx,VEGA_FAR_STEP);
    if(n==3&&regs[793]==SODOM_DISTANT_DECORATION){
        int window_anchor=(int(vr(0x90)&0x7ffu)+int(regs[798]))*256;
        int parallax_limit=int(regs[799])*256;
        return window_anchor+clamp(scrollfx-window_anchor,-parallax_limit,parallax_limit)+screenx*256;
    }
    if(regs[793]==CAVE_BACKGROUNDS&&(n==1||n==2))
        return fitted_background_x(n,scrollfx,screenx,n==1?256:238);
    if(regs[793]==BLANKA_BACKGROUNDS&&(n==1||n==2))
        return fitted_background_x(n,scrollfx,screenx,256);
    if(regs[793]==SAGAT_BACKGROUND&&n==1&&(vr(0x9a)&2u)!=0u){
        // NBG1 ornaments are cut to the statue on NBG0. The first line's
        // NBG0 phase is the statue's horizontal position, above the floor.
        uint table=((vr(0xa0)&7u)<<17)|(((vr(0xa2)>>1)&0x7fffu)<<2);
        int scroll=int(((vr(0x70)&0x7ffu)<<8)|(vr(0x72)>>8));
        int statue=sext19(scroll+int((v32(table)>>8)&0x7ffffu));
        return statue+screenx*256;
    }
    uint art=regs[794u+uint(n-1)*2u];
    if(art==0u)return nativefx;
    uint limits=regs[795u+uint(n-1)*2u];
    int left=int(art&65535u),right=int(art>>16u);
    int lo=int(limits&65535u),hi=int(limits>>16u);
    if(n==2&&regs[793]==SAGAT_BACKGROUND){
        // The statue occludes the middle of this plane. Keep both visible
        // sides inside their painted sky and landscape at native dot scale.
        int width=int(regs[256]);
        int x=screenx+int(regs[784]);
        int start=x<width/2?left:right-width-(hi-lo);
        int motion=clamp(scrollfx-lo*256,0,(hi-lo)*256);
        return (start+x)*256+motion;
    }
    return alpha_wide_background_x(scrollfx,screenx,int(regs[784]),int(regs[256]),left,right,lo,hi);
}
