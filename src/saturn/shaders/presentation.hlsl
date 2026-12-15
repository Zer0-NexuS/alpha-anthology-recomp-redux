// Final Windows GPU filtering and scaling. Indexed game textures remain nearest.
Texture2D<float4> sourceImage : register(t0);
SamplerState linearSampler : register(s0);
RWTexture2D<float4> outputImage : register(u0);
cbuffer Settings : register(b0){uint2 sourceSize;uint2 outputSize;uint filterFlags;uint integerFactor;uint2 reserved;};
uint2 contentOrigin(){return uint2(reserved.x&65535u,reserved.x>>16u);}
uint2 contentSize(){uint2 size=uint2(reserved.y&65535u,reserved.y>>16u);return uint2(size.x!=0u?size.x:sourceSize.x,size.y!=0u?size.y:sourceSize.y);}
float4 fetch(int2 p){p=clamp(p,int2(0,0),int2(contentSize())-1);p+=int2(contentOrigin());return sourceImage.Load(int3(p,0));}
float4 sharp(float2 uv){
 uint factor=max(1u,integerFactor);float2 inverseFactor=1.0/float2(uint2(factor,factor));float2 p=uv*float2(contentSize()*factor)-0.5;
 int2 lo=int2(floor(p));float2 weight=frac(p);
 float4 a=fetch(int2(floor(float2(lo)*inverseFactor))),b=fetch(int2(floor(float2(lo+int2(1,0))*inverseFactor)));
 float4 c=fetch(int2(floor(float2(lo+int2(0,1))*inverseFactor))),d=fetch(int2(floor(float2(lo+int2(1,1))*inverseFactor)));
 return lerp(lerp(a,b,weight.x),lerp(c,d,weight.x),weight.y);
}
[numthreads(8,8,1)]
void main(uint3 id : SV_DispatchThreadID){
 uint2 p=id.xy;if(any(p>=outputSize))return;float2 uv=(float2(p)+0.5)/float2(outputSize);float4 colour;
 if((filterFlags&4u)!=0u)colour=sharp(uv);
 else if((filterFlags&8u)!=0u){float2 q=clamp(uv*float2(contentSize()),float2(0.5,0.5),float2(contentSize())-0.5);q+=float2(contentOrigin());colour=sourceImage.SampleLevel(linearSampler,q/float2(sourceSize),0);}
 else {uint factor=(filterFlags&1u)!=0u?2u:1u;uint2 virtualPixel=uint2(uv*float2(contentSize()*factor));colour=fetch(int2(virtualPixel/factor));}
 if((filterFlags&2u)!=0u){
  float phase=(float(p.y)+0.5)*float(contentSize().y)/float(outputSize.y);
  float scan=0.87-0.13*cos(6.28318530718*phase);float2 position=uv*2.0-1.0;
  float vignette=1.0-0.12*dot(position,position);float3 triad=float3(p.x%3u==0u?1.0:0.94,p.x%3u==1u?1.0:0.94,p.x%3u==2u?1.0:0.94);
  colour.rgb*=scan*vignette*triad;
 }
 outputImage[p]=float4(saturate(colour.rgb),1.0);
}
