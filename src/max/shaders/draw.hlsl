// Original GE fragment semantics, executed by Windows D3D11 compute.
// Protocol: max/gpu_protocol.h. No texture or pixel decoding on the CPU.
StructuredBuffer<uint> commands:register(t0);
StructuredBuffer<uint> textureBytes:register(t1);
StructuredBuffer<uint> paletteBytes:register(t2);
RWStructuredBuffer<uint> framebuffer:register(u0);
RWStructuredBuffer<uint> depthbuffer:register(u1);
StructuredBuffer<uint> tiles:register(t3);
cbuffer Dispatch:register(b0){uint firstCommand;uint firstPalette;uint dispatchWidth;uint dispatchHeight;};
static uint commandBase=0u;
static uint paletteBase=0u;
uint reg(uint i){return commands[commandBase+i];}
uint byteAt(uint a){return (textureBytes[a>>2]>>((a&3u)*8u))&255u;}
uint tex16(uint a){return byteAt(a)|(byteAt(a+1u)<<8);}
uint tex32(uint a){return tex16(a)|(tex16(a+2u)<<16);}
uint palByte(uint a){a+=paletteBase;return (paletteBytes[a>>2]>>((a&3u)*8u))&255u;}
uint4 channels(uint c){return uint4(c&255u,(c>>8)&255u,(c>>16)&255u,c>>24);}
uint pack(uint4 c){c=min(c,255u);return c.x|(c.y<<8)|(c.z<<16)|(c.w<<24);}
uint4 expand(uint p,uint fmt){
 if(fmt==3u)return channels(p);
 if(fmt==0u){uint r=p&31u,g=(p>>5)&63u,b=(p>>11)&31u;return uint4((r<<3)|(r>>2),(g<<2)|(g>>4),(b<<3)|(b>>2),255u);}
 if(fmt==1u){uint r=p&31u,g=(p>>5)&31u,b=(p>>10)&31u;return uint4((r<<3)|(r>>2),(g<<3)|(g>>2),(b<<3)|(b>>2),(p&32768u)?255u:0u);}
 return uint4((p&15u)*17u,((p>>4)&15u)*17u,((p>>8)&15u)*17u,((p>>12)&15u)*17u);
}
uint packedTarget(uint4 c,uint fmt){
 c=min(c,255u);if(fmt==3u)return pack(c);
 if(fmt==0u)return(c.x>>3)|((c.y>>2)<<5)|((c.z>>3)<<11);
 if(fmt==1u)return(c.x>>3)|((c.y>>3)<<5)|((c.z>>3)<<10)|((c.w>>7)<<15);
 return(c.x>>4)|((c.y>>4)<<4)|((c.z>>4)<<8)|((c.w>>4)<<12);
}
uint4 clut(uint idx){uint e=((idx>>reg(17))&reg(18))|(reg(19)<<4),fmt=reg(16);if(e>=(fmt==3u?256u:512u))return 0u;uint a=e*(fmt==3u?4u:2u);uint p=palByte(a)|(palByte(a+1u)<<8);if(fmt==3u)p|=(palByte(a+2u)<<16)|(palByte(a+3u)<<24);return expand(p,fmt);}
uint4 sampleTexture(float u,float v){
 int x=int(floor(u)),y=int(floor(v));x=reg(10)!=0u?clamp(x,0,int(reg(6))-1):(x&(int(reg(6))-1));y=reg(11)!=0u?clamp(y,0,int(reg(7))-1):(y&(int(reg(7))-1));
 uint fmt=reg(8),bits=fmt==4u?4u:fmt==5u?8u:(fmt==3u||fmt==7u)?32u:16u;
 uint xb=uint(x)*bits/8u,rowBytes=reg(5)*bits/8u;uint offset=reg(9)!=0u?((uint(y)>>3)*(rowBytes/16u)+(xb>>4))*128u+(uint(y)&7u)*16u+(xb&15u):uint(y)*rowBytes+xb;uint a=reg(4)+offset;
 if(fmt<4u)return expand(fmt==3u?tex32(a):tex16(a),fmt);
 uint index=fmt==4u?(byteAt(a)>>((uint(x)&1u)*4u))&15u:fmt==5u?byteAt(a):fmt==6u?tex16(a):tex32(a);return clut(index);
}
uint4 combine(uint4 t,uint4 c){
 uint4 o;uint ta=reg(13),fn=reg(12);
 if(fn==0u){o=(t*c+127u)/255u;o.w=ta!=0u?o.w:c.w;}
 else if(fn==1u){o.xyz=ta!=0u?(t.xyz*t.w+c.xyz*(255u-t.w)+127u)/255u:t.xyz;o.w=c.w;}
 else if(fn==2u){uint4 e=channels(reg(15));o.xyz=(c.xyz*(255u-t.xyz)+e.xyz*t.xyz+127u)/255u;o.w=ta!=0u?(t.w*c.w+127u)/255u:c.w;}
 else if(fn==3u){o.xyz=t.xyz;o.w=ta!=0u?t.w:c.w;}
 else {o.xyz=t.xyz+c.xyz;o.w=ta!=0u?(t.w*c.w+127u)/255u:c.w;}
 if(reg(14)!=0u)o.xyz*=2u;return min(o,255u);
}
bool compareValue(uint fn,uint a,uint b){if(fn==0u)return false;if(fn==1u)return true;if(fn==2u)return a==b;if(fn==3u)return a!=b;if(fn==4u)return a<b;if(fn==5u)return a<=b;if(fn==6u)return a>b;return a>=b;}
uint factor(uint code,bool src,uint ch,uint4 s,uint4 d,uint4 fix){uint other=src?d[ch]:s[ch];if(code==0u)return other;if(code==1u)return 255u-other;if(code==2u)return s.w;if(code==3u)return 255u-s.w;if(code==4u)return d.w;if(code==5u)return 255u-d.w;if(code==6u)return min(255u,2u*s.w);if(code==7u)return 255u-min(255u,2u*s.w);if(code==8u)return min(255u,2u*d.w);if(code==9u)return 255u-min(255u,2u*d.w);return fix[ch];}
uint4 blendColor(uint4 s,uint4 d){
 int4 o=int4(0,0,0,int(s.w));uint4 sf=channels(reg(24)),df=channels(reg(25));
 for(uint ch=0u;ch<3u;++ch){int sv=int((s[ch]*factor(reg(21),true,ch,s,d,sf)+127u)/255u),dv=int((d[ch]*factor(reg(22),false,ch,s,d,df)+127u)/255u);uint op=reg(23);o[ch]=op==0u?sv+dv:op==1u?sv-dv:op==2u?dv-sv:op==3u?int(min(s[ch],d[ch])):op==4u?int(max(s[ch],d[ch])):abs(int(s[ch])-int(d[ch]));}return uint4(clamp(o,0,255));
}
int2 vertexXY(uint n){uint b=43u+n*7u;return int2(int(reg(b)),int(reg(b+1u)));}
float3 vertexUVZ(uint n){uint b=43u+n*7u;return float3(asfloat(reg(b+4u)),asfloat(reg(b+5u)),asfloat(reg(b+2u)));}
int edge(int2 a,int2 b,int2 p){return(b.x-a.x)*(p.y-a.y)-(b.y-a.y)*(p.x-a.x);}
bool topLeft(int2 a,int2 b,int sign){int2 d=(b-a)*sign;return d.y<0||(d.y==0&&d.x>0);}
void shade(uint3 id){
 int2 p=int2(id.xy);if(id.x>=dispatchWidth||id.y>=dispatchHeight||id.x>=reg(2)||id.y>=reg(3))return;
 if(p.x<int(reg(30))||p.y<int(reg(31))||p.x>int(reg(32))||p.y>int(reg(33)))return;
 int2 a=vertexXY(0u),b=vertexXY(1u);float3 uvz;uint4 color;
 if(reg(0)==1u){int2 lo=min(a,b),hi=max(a,b);if(any(a==b)||any(p<lo)||any(p>=hi))return;float2 delta=float2(b-a);float3 av=vertexUVZ(0u),bv=vertexUVZ(1u);float2 stepUV=(bv.xy-av.xy)/delta;uvz=float3(av.x+(float(p.x-a.x)+0.5f)*stepUV.x,av.y+(float(p.y-a.y)+0.5f)*stepUV.y,bv.z);color=channels(reg(53));}
 else {int2 c=vertexXY(2u);if(reg(49)!=0u||reg(56)!=0u||reg(63)!=0u)return;int area=edge(a,b,c);if(area==0)return;int sign=area>0?1:-1;
  int w0=2*edge(a,b,p)+(b.x-a.x)-(b.y-a.y),w1=2*edge(b,c,p)+(c.x-b.x)-(c.y-b.y),w2=2*edge(c,a,p)+(a.x-c.x)-(a.y-c.y);
  int e0=w0*sign,e1=w1*sign,e2=w2*sign;if(e0<0||(e0==0&&!topLeft(a,b,sign))||e1<0||(e1==0&&!topLeft(b,c,sign))||e2<0||(e2==0&&!topLeft(c,a,sign)))return;
  float inv=0.5f/float(area),la=float(w1)*inv,lb=float(w2)*inv,lc=float(w0)*inv;uvz=vertexUVZ(0u)*la+vertexUVZ(1u)*lb+vertexUVZ(2u)*lc;color=channels(reg(60));
  if(reg(34)!=0u)color=uint4(float4(channels(reg(46)))*la+float4(channels(reg(53)))*lb+float4(color)*lc+0.5f);
 }
 uint at=id.y*dispatchWidth+id.x,fmt=reg(1),z=uint(clamp(uvz.z,0.0f,65535.0f)+0.5f);uint4 destination=expand(framebuffer[at],fmt);
 if(reg(35)!=0u){if(reg(38)!=0u)depthbuffer[at]=z;if(reg(36)==0u&&reg(37)==0u)return;if(reg(36)==0u)color.xyz=destination.xyz;if(reg(37)==0u)color.w=destination.w;}
 else {if(reg(42)!=0u)color=combine(sampleTexture(uvz.x,uvz.y),color);if(reg(26)!=0u&&!compareValue(reg(27),color.w&reg(29),reg(28)&reg(29)))return;if(reg(39)!=0u){if(!compareValue(reg(40),z,depthbuffer[at]))return;if(reg(41)!=0u)depthbuffer[at]=z;}if(reg(20)!=0u)color=blendColor(color,destination);}
 framebuffer[at]=packedTarget(color,fmt);
}
[numthreads(16,16,1)]
void main(uint3 id:SV_DispatchThreadID){commandBase=firstCommand;paletteBase=firstPalette;shade(id);}
// Each thread owns one pixel and executes its tile's ordered command list.
// Commands can share a single dispatch without cross-pixel read/write races.
[numthreads(16,16,1)]
void batchmain(uint3 id:SV_DispatchThreadID){
 if(id.x>=dispatchWidth||id.y>=dispatchHeight)return;
 uint tile=((id.y>>4)*((dispatchWidth+15u)>>4)+(id.x>>4))*2u;
 uint start=tiles[tile],count=tiles[tile+1u];
 for(uint i=0u;i<count;++i){uint n=tiles[start+i];commandBase=n*64u;paletteBase=n*1024u;shade(id);}
}
