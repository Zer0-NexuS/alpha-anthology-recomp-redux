StructuredBuffer<uint> sourceFramebuffer : register(t0);
StructuredBuffer<uint> sourceMesh : register(t1);
RWStructuredBuffer<uint> targetFramebuffer : register(u0);
RWStructuredBuffer<uint> targetMesh : register(u1);
cbuffer Geometry : register(b0){int originX;int originY;uint sourceWidth;uint sourceHeight;};
[numthreads(8,8,1)]
void main(uint3 id : SV_DispatchThreadID){
 uint2 p=id.xy;if(p.x>=512u||p.y>=256u)return;
 int2 q=int2(p)-int2(originX,originY);bool valid=all(q>=0)&&q.x<int(sourceWidth)&&q.y<int(sourceHeight);
 for(uint bank=0;bank<2;++bank){uint dest=bank*131072u+p.y*512u+p.x,src=bank*131072u+uint(q.y)*512u+uint(q.x);targetFramebuffer[dest]=valid?sourceFramebuffer[src]:0u;targetMesh[dest]=valid?sourceMesh[src]:0u;}
}
