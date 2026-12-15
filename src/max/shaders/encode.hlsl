// Copy GPU-owned packed target bytes into an immutable encoded texture or
// an explicit CPU-read staging request. No CPU raster or palette expansion.
StructuredBuffer<uint> sourcePixels:register(t0);
RWStructuredBuffer<uint> encoded:register(u0);
cbuffer Copy:register(b0){uint sourceWidth;uint sourceHeight;uint sourceStride;uint sourceFormat;uint sourceAddress;uint guestAddress;uint destinationByteOffset;uint copyBytes;};
[numthreads(64,1,1)]
void main(uint3 id:SV_DispatchThreadID){
 uint word=id.x;if(word*4u>=copyBytes)return;uint bytesPerPixel=sourceFormat==3u?4u:2u;
 uint at=destinationByteOffset/4u+word,value=encoded[at];
 for(uint i=0u;i<4u;++i){uint a=guestAddress+word*4u+i;if(word*4u+i>=copyBytes||a<sourceAddress)continue;uint offset=a-sourceAddress,pixel=offset/bytesPerPixel,x=pixel%sourceStride,y=pixel/sourceStride;if(x>=sourceWidth||y>=sourceHeight)continue;uint b=(sourcePixels[y*sourceWidth+x]>>((offset%bytesPerPixel)*8u))&255u;value=(value&~(255u<<(i*8u)))|(b<<(i*8u));}
 encoded[at]=value;
}
