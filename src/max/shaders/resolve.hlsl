StructuredBuffer<uint> nativePixels:register(t0);
RWTexture2D<float4> image:register(u0);
cbuffer View:register(b0){uint sourceWidth;uint format;uint originX;uint originY;uint width;uint height;uint unused0;uint unused1;};
[numthreads(8,8,1)]
void main(uint3 id:SV_DispatchThreadID){
 if(id.x>=width||id.y>=height)return;
 uint p=nativePixels[(id.y+originY)*sourceWidth+id.x+originX];uint3 c;
 if(format==0u){uint r=p&31u,g=(p>>5)&63u,b=(p>>11)&31u;c=uint3((r<<3)|(r>>2),(g<<2)|(g>>4),(b<<3)|(b>>2));}
 else if(format==1u){uint r=p&31u,g=(p>>5)&31u,b=(p>>10)&31u;c=uint3((r<<3)|(r>>2),(g<<3)|(g>>2),(b<<3)|(b>>2));}
 else if(format==2u)c=uint3((p&15u)*17u,((p>>4)&15u)*17u,((p>>8)&15u)*17u);
 else c=uint3(p&255u,(p>>8)&255u,(p>>16)&255u);
 image[id.xy]=float4(float3(c)/255.0f,1.0f);
}
