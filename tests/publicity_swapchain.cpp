// Private real-window API check; no timing or Windows performance claims.
#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <cstdio>
#include <stdexcept>
int main(){try{
 SDL_SetMainReady();if(!SDL_Init(SDL_INIT_VIDEO))throw std::runtime_error(SDL_GetError());
 auto*w=SDL_CreateWindow("Capcom Power System Changer display check",960,540,SDL_WINDOW_RESIZABLE);if(!w)throw std::runtime_error(SDL_GetError());
 auto*d=SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV,false,"vulkan");if(!d||!SDL_ClaimWindowForGPUDevice(d,w))throw std::runtime_error(SDL_GetError());
 for(auto mode:{SDL_GPU_PRESENTMODE_VSYNC,SDL_GPU_PRESENTMODE_IMMEDIATE,SDL_GPU_PRESENTMODE_VSYNC}){
  if(!SDL_WindowSupportsGPUPresentMode(d,w,mode)||!SDL_SetGPUSwapchainParameters(d,w,SDL_GPU_SWAPCHAINCOMPOSITION_SDR,mode))throw std::runtime_error(SDL_GetError());
  auto*c=SDL_AcquireGPUCommandBuffer(d);SDL_GPUTexture*image=nullptr;Uint32 width=0,height=0;if(!SDL_WaitAndAcquireGPUSwapchainTexture(c,w,&image,&width,&height)||!image||width!=960||height!=540)throw std::runtime_error("Swapchain dimensions differ");
  SDL_GPUColorTargetInfo target{};target.texture=image;target.load_op=SDL_GPU_LOADOP_CLEAR;target.store_op=SDL_GPU_STOREOP_STORE;target.clear_color={.1,.2,.3,1};auto*p=SDL_BeginGPURenderPass(c,&target,1,nullptr);if(!p)throw std::runtime_error(SDL_GetError());SDL_EndGPURenderPass(p);if(!SDL_SubmitGPUCommandBuffer(c))throw std::runtime_error(SDL_GetError());
 }
 if(!SDL_SetWindowFullscreen(w,true)||!SDL_SetWindowFullscreen(w,false))throw std::runtime_error(SDL_GetError());
 SDL_WaitForGPUIdle(d);SDL_ReleaseWindowFromGPUDevice(d,w);SDL_DestroyGPUDevice(d);SDL_DestroyWindow(w);SDL_Quit();puts("PUBLICITY_WINDOW passed=1 vsync_on_off_on=1 acquired_and_presented=3 fullscreen_on_off=1 private_reference=1 windows_execution=0");return 0;
}catch(const std::exception&e){std::fprintf(stderr,"%s\n",e.what());return 1;}}
