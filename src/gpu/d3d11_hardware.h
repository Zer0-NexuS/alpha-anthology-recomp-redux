#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <SDL3/SDL.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <stdexcept>
#include <string>
namespace alpha::gpu {
struct HardwareDevice {
 Microsoft::WRL::ComPtr<ID3D11Device> device;
 Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
 Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
 DXGI_ADAPTER_DESC1 descriptor{};
 std::string name;
};
inline HardwareDevice hardwareDevice(SDL_Renderer *renderer){
 auto require=[](HRESULT result,const char *operation){if(FAILED(result))throw std::runtime_error(operation);};HardwareDevice out;
 auto *native=static_cast<ID3D11Device*>(SDL_GetPointerProperty(SDL_GetRendererProperties(renderer),SDL_PROP_RENDERER_D3D11_DEVICE_POINTER,nullptr));
 if(!native)throw std::runtime_error("A Windows Direct3D 11 hardware renderer is required");out.device=native;
 if(native->GetFeatureLevel()<D3D_FEATURE_LEVEL_11_0)throw std::runtime_error("Direct3D feature level 11.0 or newer is required");
 Microsoft::WRL::ComPtr<IDXGIDevice> dxgi;require(out.device.As(&dxgi),"Query DXGI device");require(dxgi->GetAdapter(&out.adapter),"Get GPU adapter");
 Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;require(out.adapter.As(&adapter),"Query GPU adapter");require(adapter->GetDesc1(&out.descriptor),"Get GPU description");
 if(out.descriptor.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)throw std::runtime_error("Software graphics adapters are disabled; a hardware Direct3D GPU is required");
 char label[512];const int n=WideCharToMultiByte(CP_UTF8,0,out.descriptor.Description,-1,label,sizeof(label),nullptr,nullptr);out.name=n>0?label:"Direct3D GPU";native->GetImmediateContext(&out.context);return out;
}
}
