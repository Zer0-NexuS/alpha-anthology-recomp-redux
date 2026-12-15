#pragma once
#include "d3d11_resources.h"
#include "../saturn/shaders/precompiled.h"
#include <array>
#include <cmath>
#include <memory>
namespace alpha::gpu {
// Shared final GPU filtering, using the byte-identical Saturn program.
class D3D11Presentation {
 SDL_Renderer *renderer_;ID3D11Device *device_;ID3D11DeviceContext *context_;
 Microsoft::WRL::ComPtr<ID3D11ComputeShader> program_;
 Microsoft::WRL::ComPtr<ID3D11Buffer> settings_;
 Microsoft::WRL::ComPtr<ID3D11SamplerState> sampler_;
 std::array<std::unique_ptr<RgbaSurface>,2> outputs_;unsigned index_=0,lastFlags_=0;std::uint64_t lastRevision_=~std::uint64_t(0);
public:
 D3D11Presentation(SDL_Renderer *renderer,ID3D11Device *device,ID3D11DeviceContext *context):renderer_(renderer),device_(device),context_(context){
  requireD3D(device_->CreateComputeShader(saturn::precompiled::presentation,sizeof(saturn::precompiled::presentation),nullptr,&program_),"Create shared GPU presentation program");D3D11_BUFFER_DESC cb{};cb.ByteWidth=32;cb.Usage=D3D11_USAGE_DEFAULT;cb.BindFlags=D3D11_BIND_CONSTANT_BUFFER;requireD3D(device_->CreateBuffer(&cb,nullptr,&settings_),"Create GPU presentation constants");D3D11_SAMPLER_DESC s{};s.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;s.AddressU=s.AddressV=s.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;s.MaxLOD=D3D11_FLOAT32_MAX;requireD3D(device_->CreateSamplerState(&s,&sampler_),"Create GPU presentation sampler");
 }
 void draw(ID3D11ShaderResourceView *source,unsigned sourceWidth,unsigned sourceHeight,std::uint64_t revision,const SDL_FRect& destination,unsigned flags){
  if(!source||!sourceWidth||!sourceHeight)return;unsigned w=unsigned(std::max(1l,std::lround(destination.w))),h=unsigned(std::max(1l,std::lround(destination.h)));
  bool resized=!outputs_[0]||outputs_[0]->width!=w||outputs_[0]->height!=h;
  if(resized){if(!SDL_FlushRenderer(renderer_))throw std::runtime_error(SDL_GetError());for(auto& out:outputs_){out=std::make_unique<RgbaSurface>();out->ensure(device_,renderer_,w,h,true);}lastRevision_=~std::uint64_t(0);}
  if(lastRevision_!=revision||lastFlags_!=flags){if(!SDL_FlushRenderer(renderer_))throw std::runtime_error(SDL_GetError());index_^=1;std::array<std::uint32_t,8> cb{sourceWidth,sourceHeight,w,h,flags,std::clamp(std::min(w/sourceWidth,h/sourceHeight),1u,8u),0,sourceWidth|(sourceHeight<<16)};context_->UpdateSubresource(settings_.Get(),0,nullptr,cb.data(),0,0);unbindCompute(context_);auto *output=outputs_[index_]->write.Get();auto *constant=settings_.Get();auto *sampler=sampler_.Get();context_->CSSetShader(program_.Get(),nullptr,0);context_->CSSetShaderResources(0,1,&source);context_->CSSetUnorderedAccessViews(0,1,&output,nullptr);context_->CSSetConstantBuffers(0,1,&constant);context_->CSSetSamplers(0,1,&sampler);context_->Dispatch((w+7)/8,(h+7)/8,1);unbindCompute(context_);lastRevision_=revision;lastFlags_=flags;}
  if(!SDL_RenderTexture(renderer_,outputs_[index_]->texture,nullptr,&destination))throw std::runtime_error(SDL_GetError());
 }
};
}
