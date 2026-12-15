#include "d3d11_renderer.h"
#include "shaders/precompiled.h"
#include "../gpu/d3d11_presentation.h"
#include <unordered_map>
#include <cstdio>
namespace alpha::max {
using Microsoft::WRL::ComPtr;
using namespace alpha::gpu;
struct D3D11Renderer::Impl {
 SDL_Renderer *renderer; HardwareDevice hardware; D3D11Presentation presentation;
 DWORD owner=GetCurrentThreadId();
 ComPtr<ID3D11ComputeShader> raster,batch,resolve,encode,decode;
 ComPtr<ID3D11Buffer> constants,view;
 StructuredBuffer commands,textures,palettes,tiles,encoded; RgbaSurface scene;
 struct Target {unsigned width=0,height=0,stride=0,format=0;StructuredBuffer pixels,depth;std::uint64_t revision=0;};
 std::unordered_map<std::uint32_t,Target> targets;std::uint64_t displayRevision=0;
 Impl(SDL_Renderer *r):renderer(r),hardware(hardwareDevice(r)),presentation(r,hardware.device.Get(),hardware.context.Get()){
  auto program=[&](auto& blob,auto& output,const char *name){requireD3D(hardware.device->CreateComputeShader(blob,sizeof(blob),nullptr,&output),name);};
  program(precompiled::draw,raster,"Create MAX GPU drawing program");
  program(precompiled::draw_batch,batch,"Create MAX GPU batch program");
  program(precompiled::resolve,resolve,"Create MAX GPU canvas program");
  program(precompiled::encode,encode,"Create MAX GPU memory export program");
  program(precompiled::decode,decode,"Create MAX GPU memory import program");
  D3D11_BUFFER_DESC d{};d.ByteWidth=16;d.Usage=D3D11_USAGE_DEFAULT;d.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
  requireD3D(hardware.device->CreateBuffer(&d,nullptr,&constants),"Create MAX drawing constants");d.ByteWidth=32;
  requireD3D(hardware.device->CreateBuffer(&d,nullptr,&view),"Create MAX canvas constants");
  std::fprintf(stderr,"MAX_GPU backend=Direct3D11 hardware=true renderer=%s cpu_pixel_raster=false\n",hardware.name.c_str());
 }
 void checkOwner(){if(GetCurrentThreadId()!=owner)throw std::runtime_error("MAX GPU calls must remain on the window thread");}
 void begin(){if(!SDL_FlushRenderer(renderer))throw std::runtime_error(SDL_GetError());unbindCompute(hardware.context.Get());}
 void validate(const DrawPacket& p){
  if(!p.width||!p.height||p.width>512||p.height>272||p.format>3||p.commands.size()>16384||p.stride<p.width||p.stride>2048)throw std::runtime_error("Invalid MAX GPU packet");
  const unsigned count=unsigned(p.commands.size()),pixels=p.width*p.height;
  if((!p.initialPixels.empty()&&p.initialPixels.size()!=pixels)||(!p.initialDepth.empty()&&p.initialDepth.size()!=pixels)||p.palettes.size()<count*256u)throw std::runtime_error("Incomplete MAX GPU packet resources");
  const unsigned encodedWords=(p.stride*p.height*(p.format==3?4u:2u)+3)/4;
  if(!p.initialEncoded.empty()&&p.initialEncoded.size()!=encodedWords)throw std::runtime_error("Incomplete MAX encoded target");
  for(const auto& c:p.commands){
   if(c[0]>1||c[1]!=p.format||c[2]!=p.width||c[3]!=p.height)throw std::runtime_error("MAX target changes inside a drawing packet");
   if(c[42]){if(c[8]>7||!c[5]||!c[6]||!c[7]||c[6]>512||c[7]>512)throw std::runtime_error("Unsupported MAX GPU texture");unsigned bits=c[8]==4?4:c[8]==5?8:(c[8]==3||c[8]==7)?32:16;std::uint64_t bytes=std::uint64_t(c[5])*c[7]*bits/8;if(std::uint64_t(c[4])+bytes>p.textures.size()*4ull)throw std::runtime_error("MAX texture outside immutable snapshot");}
  }
  const unsigned tileCount=((p.width+15)/16)*((p.height+15)/16);
  if(!p.tiles.empty()){if(p.tiles.size()<tileCount*2)throw std::runtime_error("Incomplete MAX tile index");for(unsigned i=0;i<tileCount;++i){unsigned start=p.tiles[i*2],length=p.tiles[i*2+1];if(start<tileCount*2||start>p.tiles.size()||length>p.tiles.size()-start)throw std::runtime_error("Invalid MAX tile command range");for(unsigned n=0;n<length;++n)if(p.tiles[start+n]>=count)throw std::runtime_error("Invalid MAX tile command");}}
  for(const auto& patch:p.texturePatches)if(!targets.contains(patch.sourceTarget)||patch.textureOffset%4||patch.bytes%4||std::uint64_t(patch.textureOffset)+patch.bytes>p.textures.size()*4ull)throw std::runtime_error("Invalid MAX GPU texture dependency");
 }
 void copyEncoded(const Target& source,std::uint32_t address,StructuredBuffer& output,std::uint32_t guestAddress,unsigned byteOffset,unsigned bytes){
  auto *context=hardware.context.Get();std::array<std::uint32_t,8> cb{source.width,source.height,source.stride,source.format,address,guestAddress,byteOffset,bytes};context->UpdateSubresource(view.Get(),0,nullptr,cb.data(),0,0);unbindCompute(context);
  auto *read=source.pixels.read.Get();auto *write=output.write.Get();auto *constant=view.Get();context->CSSetShader(encode.Get(),nullptr,0);context->CSSetShaderResources(0,1,&read);context->CSSetUnorderedAccessViews(0,1,&write,nullptr);context->CSSetConstantBuffers(0,1,&constant);context->Dispatch((bytes+255)/256,1,1);unbindCompute(context);
 }
 void submit(const DrawPacket& p){
  checkOwner();validate(p);begin();const unsigned count=unsigned(p.commands.size()),pixels=p.width*p.height;auto *device=hardware.device.Get();auto *context=hardware.context.Get();auto& t=targets[p.target];bool fresh=t.width!=p.width||t.height!=p.height||t.format!=p.format||t.stride!=p.stride;
  t.pixels.ensure(device,pixels,true);t.depth.ensure(device,pixels,true);if(fresh){const UINT zero[4]{};context->ClearUnorderedAccessViewUint(t.pixels.write.Get(),zero);context->ClearUnorderedAccessViewUint(t.depth.write.Get(),zero);t.width=p.width;t.height=p.height;t.stride=p.stride;t.format=p.format;}
  if(!p.initialEncoded.empty()){encoded.upload(device,context,p.initialEncoded.data(),unsigned(p.initialEncoded.size()));std::array<std::uint32_t,4> cb{p.width,p.height,p.stride,p.format};context->UpdateSubresource(constants.Get(),0,nullptr,cb.data(),0,0);auto *read=encoded.read.Get();auto *write=t.pixels.write.Get();auto *constant=constants.Get();context->CSSetShader(decode.Get(),nullptr,0);context->CSSetShaderResources(0,1,&read);context->CSSetUnorderedAccessViews(0,1,&write,nullptr);context->CSSetConstantBuffers(0,1,&constant);context->Dispatch((p.width+15)/16,(p.height+15)/16,1);unbindCompute(context);}
  if(!p.initialPixels.empty())t.pixels.upload(device,context,p.initialPixels.data(),pixels,true);if(!p.initialDepth.empty())t.depth.upload(device,context,p.initialDepth.data(),pixels,true);
  if(count){commands.upload(device,context,p.commands.data(),count*64);const std::uint32_t zero=0;textures.upload(device,context,p.textures.empty()?&zero:p.textures.data(),p.textures.empty()?1u:unsigned(p.textures.size()),true);palettes.upload(device,context,p.palettes.data(),unsigned(p.palettes.size()));for(const auto& patch:p.texturePatches)copyEncoded(targets.at(patch.sourceTarget),patch.sourceTarget,textures,patch.guestAddress,patch.textureOffset,patch.bytes);
   bool batched=!p.tiles.empty();if(batched)tiles.upload(device,context,p.tiles.data(),unsigned(p.tiles.size()));unsigned dispatches=batched?1:count;
   for(unsigned n=0;n<dispatches;++n){std::array<std::uint32_t,4> cb{n*64,n*1024,p.width,p.height};context->UpdateSubresource(constants.Get(),0,nullptr,cb.data(),0,0);ID3D11ShaderResourceView *reads[]{commands.read.Get(),textures.read.Get(),palettes.read.Get(),batched?tiles.read.Get():nullptr};ID3D11UnorderedAccessView *writes[]{t.pixels.write.Get(),t.depth.write.Get()};auto *constant=constants.Get();context->CSSetShader(batched?batch.Get():raster.Get(),nullptr,0);context->CSSetShaderResources(0,4,reads);context->CSSetUnorderedAccessViews(0,2,writes,nullptr);context->CSSetConstantBuffers(0,1,&constant);context->Dispatch((p.width+15)/16,(p.height+15)/16,1);unbindCompute(context);}
  }++t.revision;
 }
 void draw(std::uint32_t target,unsigned x,unsigned y,unsigned width,unsigned height,const SDL_FRect& destination,unsigned flags){
  checkOwner();auto it=targets.find(target);if(it==targets.end())return;auto& t=it->second;if(!width||!height||x+width>t.width||y+height>t.height)throw std::runtime_error("MAX GPU source window outside target");begin();auto *context=hardware.context.Get();scene.ensure(hardware.device.Get(),renderer,width,height,false);std::array<std::uint32_t,8> cb{t.width,t.format,x,y,width,height,0,0};context->UpdateSubresource(view.Get(),0,nullptr,cb.data(),0,0);auto *read=t.pixels.read.Get();auto *write=scene.write.Get();auto *constant=view.Get();context->CSSetShader(resolve.Get(),nullptr,0);context->CSSetShaderResources(0,1,&read);context->CSSetUnorderedAccessViews(0,1,&write,nullptr);context->CSSetConstantBuffers(0,1,&constant);context->Dispatch((width+7)/8,(height+7)/8,1);unbindCompute(context);presentation.draw(scene.read.Get(),width,height,++displayRevision,destination,flags);
 }
 std::vector<std::uint32_t> readEncoded(std::uint32_t target){
  checkOwner();auto it=targets.find(target);if(it==targets.end())throw std::runtime_error("MAX CPU read requested an unknown GPU target");begin();auto& source=it->second;unsigned bytes=source.stride*source.height*(source.format==3?4:2),words=(bytes+3)/4;encoded.ensure(hardware.device.Get(),words,true);const UINT zero[4]{};hardware.context->ClearUnorderedAccessViewUint(encoded.write.Get(),zero);copyEncoded(source,target,encoded,target,0,bytes);return encoded.readback(hardware.device.Get(),hardware.context.Get(),words);
 }
};
D3D11Renderer::D3D11Renderer(SDL_Renderer *r):impl_(std::make_unique<Impl>(r)){}
D3D11Renderer::~D3D11Renderer()=default;
void D3D11Renderer::submit(const DrawPacket& p){impl_->submit(p);}
void D3D11Renderer::draw(std::uint32_t target,unsigned x,unsigned y,unsigned w,unsigned h,const SDL_FRect& dst,unsigned flags){impl_->draw(target,x,y,w,h,dst,flags);}
std::vector<std::uint32_t> D3D11Renderer::readNative(std::uint32_t target){impl_->checkOwner();auto it=impl_->targets.find(target);if(it==impl_->targets.end())return{};return it->second.pixels.readback(impl_->hardware.device.Get(),impl_->hardware.context.Get(),it->second.width*it->second.height);}
std::vector<std::uint32_t> D3D11Renderer::readEncoded(std::uint32_t target){return impl_->readEncoded(target);}
}
