// NAOMI native PC GPU raster. Input contains triangles and encoded VRAM only.
StructuredBuffer<uint> commands:register(t0);
StructuredBuffer<uint> videoMemory:register(t1);
StructuredBuffer<uint> registers:register(t2);
StructuredBuffer<uint> tiles:register(t3);
RWStructuredBuffer<uint> framebuffer:register(u0);
RWStructuredBuffer<uint> depthbuffer:register(u1);
cbuffer Dispatch:register(b0){uint width;uint height;uint videoMask;uint unused;};
static uint commandBase=0;
uint reg(uint i){return commands[commandBase+i];}
uint vr(uint a){return registers[a>>2];}
uint byteAt(uint a){a&=videoMask;return(videoMemory[a>>2]>>((a&3)*8))&255u;}
uint wordAt(uint a){return byteAt(a)|(byteAt(a+1)<<8);}
float4 rgba(uint p){return float4(p&255u,(p>>8)&255u,(p>>16)&255u,p>>24)/255.0;}
float4 argb(uint p){return float4((p>>16)&255u,(p>>8)&255u,p&255u,p>>24)/255.0;}
uint pack(float4 p){uint4 c=uint4(round(saturate(p)*255.0));return c.x|(c.y<<8)|(c.z<<16)|(c.w<<24);}
float4 unpack(uint p,uint fmt){
 if(fmt==3u)return argb(p);
 uint r,g,b,a;
 if(fmt==0u){r=(p>>10)&31u;g=(p>>5)&31u;b=p&31u;a=(p&32768u)?255u:0u;r=(r<<3)|(r>>2);g=(g<<3)|(g>>2);b=(b<<3)|(b>>2);}
 else if(fmt==1u){r=(p>>11)&31u;g=(p>>5)&63u;b=p&31u;a=255u;r=(r<<3)|(r>>2);g=(g<<2)|(g>>4);b=(b<<3)|(b>>2);}
 else {r=((p>>8)&15u)*17u;g=((p>>4)&15u)*17u;b=(p&15u)*17u;a=((p>>12)&15u)*17u;}
 return float4(r,g,b,a)/255.0;
}
uint twiddle(uint x,uint y,uint w,uint h){uint n=0,shift=0;w>>=1;h>>=1;while(w!=0u||h!=0u){if(h!=0u){n|=(y&1u)<<shift;y>>=1;h>>=1;++shift;}if(w!=0u){n|=(x&1u)<<shift;x>>=1;w>>=1;++shift;}}return n;}
uint mipOffset(uint w,uint fmt,bool vq,bool mip){if(!mip)return 0u;uint n=0u;for(uint size=1u;size<w;size<<=1){uint pixels=size*size;n+=vq?pixels/4u:fmt==5u?pixels/2u:fmt==6u?pixels:pixels*2u;}return n+(vq?1u:fmt==5u?2u:fmt==6u?3u:6u);}
int addressAxis(float uv,uint size,bool clampAxis,bool flipAxis){int x=int(floor(uv*float(size)));if(clampAxis)return clamp(x,0,int(size)-1);uint p=uint(x);if(flipAxis&&(p&size)!=0u)p=~p;return int(p&(size-1u));}
float4 sampleTexture(float2 uv){
 uint tcw=reg(3),tsp=reg(2),fmt=(tcw>>27)&7u;
 uint w=8u<<((tsp>>3)&7u),h=8u<<(tsp&7u);bool vq=(tcw&(1u<<30))!=0u;
 bool indexed=fmt==5u||fmt==6u,stride=(tcw&(1u<<25))!=0u;
 bool twiddled=indexed||vq||((tcw&(1u<<26))==0u&&!stride);
 if(stride&&!indexed&&!vq&&(vr(0xe4)&31u)!=0u)w=(vr(0xe4)&31u)*32u;
 uint x=uint(addressAxis(uv.x,w,reg(10)!=0u||(tsp&(1u<<16))!=0u,(tsp&(1u<<18))!=0u));
 uint y=uint(addressAxis(uv.y,h,reg(10)!=0u||(tsp&(1u<<15))!=0u,(tsp&(1u<<17))!=0u));
 uint address=(tcw&0x1fffffu)<<3,base=address+mipOffset(w,fmt,vq,(tcw&(1u<<31))!=0u);
 uint n=twiddled?twiddle(x,y,w,h):y*w+x;
 if(vq){uint block=twiddled?twiddle(x>>1,y>>1,w>>1,h>>1):(y>>1)*(w>>1)+(x>>1);uint entry=byteAt(base+2048u+block);return unpack(wordAt(address+entry*8u+((x&1u)*2u+(y&1u))*2u),fmt);}
 if(indexed){uint index=fmt==5u?(byteAt(base+n/2u)>>((n&1u)*4u))&15u:byteAt(base+n);uint bank=fmt==5u?((tcw>>21)&63u)*16u:((tcw>>25)&3u)*256u;return unpack(registers[1024u+bank+index],vr(0x108)&3u);}
 if(fmt==3u){uint pair=twiddled?twiddle(x>>1,y,w>>1,h):(y*w+x)/2u;uint at=base+pair*4u;int u=int(byteAt(at))-128,v=int(byteAt(at+2u))-128;int yy=int(byteAt(at+((x&1u)!=0u?3u:1u)));int r=yy+v*11/8,g=yy-(u*11+v*22)/32,b=yy+u*110/64;return float4(float3(clamp(int3(r,g,b),0,255))/255.0,1.0);}
 return unpack(wordAt(base+n*2u),fmt);
}
float2 xy(uint v){uint i=16u+v*7u;return float2(asfloat(reg(i)),asfloat(reg(i+1u)));}
float3 uvz(uint v){uint i=16u+v*7u;return float3(asfloat(reg(i+3u)),asfloat(reg(i+4u)),asfloat(reg(i+2u)));}
float edge(float2 a,float2 b,float2 p){return(b.x-a.x)*(p.y-a.y)-(b.y-a.y)*(p.x-a.x);}
bool topLeft(float2 a,float2 b,float sign){float2 d=(b-a)*sign;return d.y<0.0||(d.y==0.0&&d.x>0.0);}
bool depthPass(uint fn,float a,float b){if(fn==0u)return false;if(fn==1u)return a<b;if(fn==2u)return a==b;if(fn==3u)return a<=b;if(fn==4u)return a>b;if(fn==5u)return a!=b;if(fn==6u)return a>=b;return true;}
float4 factor(uint fn,bool source,float4 s,float4 d){if(fn==0u)return 0.0;if(fn==1u)return 1.0;if(fn==2u)return source?d:s;if(fn==3u)return 1.0-(source?d:s);if(fn==4u)return s.a;if(fn==5u)return 1.0-s.a;if(fn==6u)return d.a;return 1.0-d.a;}
float fogFactor(float invw){uint density=vr(0xb8);float d=float((density>>8)&255u)/128.0*exp2(float(int(density<<24)>>24));float z=clamp(invw*d,1.0,255.9999),e=floor(log2(z)),m=z*16.0/exp2(e)-16.0;uint i=uint(floor(m)+e*16.0);uint a=registers[128u+i];return lerp(float((a>>8)&255u),float(a&255u),frac(m))/255.0;}
void shade(uint2 id){
 float2 p=float2(id)+0.5;uint isp=reg(1),tsp=reg(2);bool blended=(reg(9)&1u)!=0u,punch=(reg(9)&2u)!=0u;
 if(id.x<reg(11)||id.x>=reg(13)||id.y<reg(12)||id.y>=reg(14))return;
 if(reg(4)>=2u){bool inside=p.x>=float(reg(5))&&p.y>=float(reg(6))&&p.x<float(reg(7))&&p.y<float(reg(8));if(inside!=(reg(4)==2u))return;}
 float2 a=xy(0),b=xy(1),c=xy(2);float area=edge(a,b,c);if(area==0.0)return;uint cull=(isp>>27)&3u;if((cull==2u&&area<0.0)||(cull==3u&&area>0.0))return;
 float sign=area>0.0?1.0:-1.0,e0=edge(a,b,p),e1=edge(b,c,p),e2=edge(c,a,p);
 if(e0*sign<0.0||(e0==0.0&&!topLeft(a,b,sign))||e1*sign<0.0||(e1==0.0&&!topLeft(b,c,sign))||e2*sign<0.0||(e2==0.0&&!topLeft(c,a,sign)))return;
 float3 bary=float3(e1,e2,e0)/area,az=uvz(0),bz=uvz(1),cz=uvz(2);float invw=dot(bary,float3(az.z,bz.z,cz.z));if(invw<=0.0)return;
 uint at=id.y*width+id.x;float z=log2(1.0+max(100000.0*invw,-0.999999))/34.0;if(!depthPass((isp>>29)&7u,z,asfloat(depthbuffer[at])))return;
 float4 base=(argb(reg(21))*az.z*bary.x+argb(reg(28))*bz.z*bary.y+argb(reg(35))*cz.z*bary.z)/invw;
 float4 off=(argb(reg(22))*az.z*bary.x+argb(reg(29))*bz.z*bary.y+argb(reg(36))*cz.z*bary.z)/invw;
 if((tsp&(1u<<20))==0u)base.a=1.0;float4 color=base;
 if((reg(0)&8u)!=0u){float2 uv=(az.xy*az.z*bary.x+bz.xy*bz.z*bary.y+cz.xy*cz.z*bary.z)/invw;float4 t=sampleTexture(uv);if((tsp&(1u<<19))!=0u)t.a=1.0;uint fn=(tsp>>6)&3u;if(fn==0u)color=t;else if(fn==1u)color=float4(t.rgb*base.rgb,t.a);else if(fn==2u)color=float4(lerp(base.rgb,t.rgb,t.a),base.a);else color=t*base;}
 if((reg(0)&4u)!=0u)color.rgb+=off.rgb;
 if((tsp&(1u<<21))!=0u)color=clamp(color,argb(vr(0xc0)),argb(vr(0xbc)));
 uint fog=(tsp>>22)&3u;float3 fogColor=argb(vr(0xb0)).rgb;
 if(fog==0u)color.rgb=lerp(color.rgb,fogColor,fogFactor(invw));else if(fog==1u&&(reg(0)&4u)!=0u)color.rgb=lerp(color.rgb,argb(vr(0xb4)).rgb,off.a);else if(fog==3u)color=float4(fogColor,fogFactor(invw));
 if(punch&&color.a<float(vr(0x11c)&255u)/255.0)return;
 color=saturate(color);
 if(!blended&&(isp&(1u<<26))==0u)depthbuffer[at]=asuint(z);
 if(blended){float4 dest=rgba(framebuffer[at]);color=color*factor((tsp>>29)&7u,true,color,dest)+dest*factor((tsp>>26)&7u,false,color,dest);}
 framebuffer[at]=pack(color);
}
[numthreads(16,16,1)]
void main(uint3 id:SV_DispatchThreadID){
 if(id.x>=width||id.y>=height)return;
 uint at=id.y*width+id.x;framebuffer[at]=0xff000000u;depthbuffer[at]=0u;
 uint tile=((id.y>>4)*((width+15u)>>4)+(id.x>>4))*2u,start=tiles[tile],count=tiles[tile+1u];
 for(uint i=0u;i<count;++i){commandBase=tiles[start+i]*40u;shade(id.xy);}
}
