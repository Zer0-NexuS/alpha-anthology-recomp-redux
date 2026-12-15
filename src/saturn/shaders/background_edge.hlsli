// Extend the local sky palette with a small RGB555 pattern in empty columns.
float3 stage_sky_gap(int2 sourcep, float3 backdrop)
{
    int width=int(regs[786]);
    if(sourcep.y<0||sourcep.y>=180||(sourcep.x>=0&&sourcep.x<width))return backdrop;
    if((vr(0x20)&4u)==0u||(regs[260]&4u)==0u)return backdrop;
    int scroll=int(vr(0x90)&0x7ffu);
    int left=int(regs[796]&65535u),right=int(regs[796]>>16);
    int direction=sourcep.x<0?1:-1;
    int edge=sourcep.x<0?left:right-1;
    int x=sourcep.x+scroll;
    for(int tile=1;tile<=8;++tile){
        Dot anchor=cell_dot(2,false,int2(edge+direction*tile*8-scroll,sourcep.y));
        if(anchor.opaque==0||(anchor.c.r+anchor.c.g+anchor.c.b)==0.0)continue;
        int phase=((x^(sourcep.y*3))&3);
        int shade=phase==0?-1:phase==3?1:0;
        float3 rgb=round(anchor.c*31.0);
        uint red=uint(clamp(int(rgb.r)+shade,0,31));
        uint green=uint(clamp(int(rgb.g)+shade,0,31));
        uint blue=uint(clamp(int(rgb.b)+shade,0,31));
        return rgb555(red|(green<<5u)|(blue<<10u));
    }
    return backdrop;
}
