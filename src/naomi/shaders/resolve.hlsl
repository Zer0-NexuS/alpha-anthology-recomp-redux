StructuredBuffer<uint> framebuffer:register(t0);
RWTexture2D<float4> output:register(u0);
cbuffer View:register(b0){uint width;uint height;uint unused0;uint unused1;};
[numthreads(8,8,1)]
void main(uint3 id:SV_DispatchThreadID){if(id.x>=width||id.y>=height)return;uint p=framebuffer[id.y*width+id.x];output[id.xy]=float4(p&255u,(p>>8)&255u,(p>>16)&255u,p>>24)/255.0;}
