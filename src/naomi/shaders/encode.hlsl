StructuredBuffer<uint> framebuffer:register(t0);
RWStructuredBuffer<uint> encoded:register(u0);
cbuffer View:register(b0){uint width;uint height;uint format;uint alphaThreshold;};
uint bpp(){return format==2u?3u:format==3u?4u:2u;}
uint encodePixel(uint p){uint r=p&255u,g=(p>>8)&255u,b=(p>>16)&255u;
 if(format==0u)return((r>>3)<<10)|((g>>3)<<5)|(b>>3);
 if(format==1u)return((r>>3)<<11)|((g>>2)<<5)|(b>>3);
 if(format==4u)return 0xf000u|((r>>4)<<8)|((g>>4)<<4)|(b>>4);
 if(format==5u)return((p>>24)>=alphaThreshold?0x8000u:0u)|((r>>3)<<10)|((g>>3)<<5)|(b>>3);
 return b|(g<<8)|(r<<16)|(format==3u?0xff000000u:0u);
}
[numthreads(64,1,1)]
void main(uint3 id:SV_DispatchThreadID){uint bytes=width*height*bpp(),base=id.x*4u;if(base>=bytes)return;uint result=0u;for(uint lane=0u;lane<4u;++lane){uint at=base+lane;if(at<bytes){uint pixel=encodePixel(framebuffer[at/bpp()]);result|=((pixel>>((at%bpp())*8u))&255u)<<(lane*8u);}}encoded[id.x]=result;}
