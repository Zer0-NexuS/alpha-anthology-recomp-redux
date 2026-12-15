StructuredBuffer<uint> encoded:register(t0);
RWStructuredBuffer<uint> target:register(u0);
cbuffer Copy:register(b0){uint width;uint height;uint stride;uint format;};
[numthreads(16,16,1)]
void main(uint3 id:SV_DispatchThreadID){if(id.x>=width||id.y>=height)return;uint pixel=id.y*stride+id.x;target[id.y*width+id.x]=format==3u?encoded[pixel]:(encoded[pixel/2u]>>((pixel&1u)*16u))&65535u;}
