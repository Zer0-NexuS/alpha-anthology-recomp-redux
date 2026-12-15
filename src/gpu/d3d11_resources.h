#pragma once
#include "d3d11_hardware.h"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>
namespace alpha::gpu {
inline void requireD3D(HRESULT status,const char *operation){if(FAILED(status))throw std::runtime_error(operation);}
inline void unbindCompute(ID3D11DeviceContext *context){ID3D11ShaderResourceView *reads[8]{};ID3D11UnorderedAccessView *writes[8]{};context->CSSetShaderResources(0,8,reads);context->CSSetUnorderedAccessViews(0,8,writes,nullptr);}
struct StructuredBuffer {
 Microsoft::WRL::ComPtr<ID3D11Buffer> data;
 Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> read;
 Microsoft::WRL::ComPtr<ID3D11UnorderedAccessView> write;
 unsigned capacity=0;bool writable=false;
 void ensure(ID3D11Device *device,unsigned words,bool output=false){
  if(!words||words>16777216u)throw std::runtime_error("GPU buffer size outside limit");if(capacity>=words&&writable==output)return;
  unsigned size=4;while(size<words)size*=2;data.Reset();read.Reset();write.Reset();capacity=0;
  D3D11_BUFFER_DESC d{};d.ByteWidth=size*4;d.Usage=D3D11_USAGE_DEFAULT;d.BindFlags=D3D11_BIND_SHADER_RESOURCE|(output?D3D11_BIND_UNORDERED_ACCESS:0);d.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;d.StructureByteStride=4;
  requireD3D(device->CreateBuffer(&d,nullptr,&data),"Create GPU buffer");D3D11_SHADER_RESOURCE_VIEW_DESC r{};r.Format=DXGI_FORMAT_UNKNOWN;r.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;r.Buffer.NumElements=size;requireD3D(device->CreateShaderResourceView(data.Get(),&r,&read),"Create GPU buffer view");
  if(output){D3D11_UNORDERED_ACCESS_VIEW_DESC w{};w.Format=DXGI_FORMAT_UNKNOWN;w.ViewDimension=D3D11_UAV_DIMENSION_BUFFER;w.Buffer.NumElements=size;requireD3D(device->CreateUnorderedAccessView(data.Get(),&w,&write),"Create GPU buffer output");}capacity=size;writable=output;
 }
 void upload(ID3D11Device *device,ID3D11DeviceContext *context,const void *source,unsigned words,bool output=false){ensure(device,words,output);D3D11_BOX box{0,0,0,words*4u,1,1};context->UpdateSubresource(data.Get(),0,&box,source,0,0);}
 std::vector<std::uint32_t> readback(ID3D11Device *device,ID3D11DeviceContext *context,unsigned words)const{
  if(words>capacity)throw std::runtime_error("GPU readback size outside buffer");D3D11_BUFFER_DESC d{};data->GetDesc(&d);d.Usage=D3D11_USAGE_STAGING;d.BindFlags=d.MiscFlags=d.StructureByteStride=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;Microsoft::WRL::ComPtr<ID3D11Buffer> staging;requireD3D(device->CreateBuffer(&d,nullptr,&staging),"Create GPU readback buffer");context->CopyResource(staging.Get(),data.Get());D3D11_MAPPED_SUBRESOURCE mapped{};requireD3D(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped),"Read GPU buffer");auto *p=static_cast<const std::uint32_t*>(mapped.pData);std::vector<std::uint32_t> out(p,p+words);context->Unmap(staging.Get(),0);return out;
 }
};
struct RgbaSurface {
 Microsoft::WRL::ComPtr<ID3D11Texture2D> data;Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> read;Microsoft::WRL::ComPtr<ID3D11UnorderedAccessView> write;SDL_Texture *texture=nullptr;unsigned width=0,height=0;
 RgbaSurface()=default;RgbaSurface(const RgbaSurface&)=delete;~RgbaSurface(){if(texture)SDL_DestroyTexture(texture);}
 void ensure(ID3D11Device *device,SDL_Renderer *renderer,unsigned w,unsigned h,bool wrap){
  if(!w||!h||w>8192||h>8192)throw std::runtime_error("Invalid GPU image dimensions");if(width==w&&height==h&&bool(texture)==wrap)return;
  if(texture){SDL_DestroyTexture(texture);texture=nullptr;}data.Reset();read.Reset();write.Reset();D3D11_TEXTURE2D_DESC d{};d.Width=w;d.Height=h;d.MipLevels=d.ArraySize=1;d.Format=DXGI_FORMAT_R8G8B8A8_UNORM;d.SampleDesc.Count=1;d.Usage=D3D11_USAGE_DEFAULT;d.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS;
  requireD3D(device->CreateTexture2D(&d,nullptr,&data),"Create GPU image");requireD3D(device->CreateShaderResourceView(data.Get(),nullptr,&read),"Create GPU image view");requireD3D(device->CreateUnorderedAccessView(data.Get(),nullptr,&write),"Create GPU image output");
  if(wrap){auto props=SDL_CreateProperties();if(!props)throw std::runtime_error(SDL_GetError());bool valid=SDL_SetNumberProperty(props,SDL_PROP_TEXTURE_CREATE_FORMAT_NUMBER,SDL_PIXELFORMAT_ABGR8888)&&SDL_SetNumberProperty(props,SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER,w)&&SDL_SetNumberProperty(props,SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER,h)&&SDL_SetPointerProperty(props,SDL_PROP_TEXTURE_CREATE_D3D11_TEXTURE_POINTER,data.Get());if(valid)texture=SDL_CreateTextureWithProperties(renderer,props);SDL_DestroyProperties(props);if(!texture)throw std::runtime_error(SDL_GetError());if(!SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_NONE)||!SDL_SetTextureScaleMode(texture,SDL_SCALEMODE_NEAREST))throw std::runtime_error(SDL_GetError());}
  width=w;height=h;
 }
};
}
