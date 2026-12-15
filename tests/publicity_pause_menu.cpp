#include "../src/publicity/pause_menu.h"
#include "../third_party/libchdr/deps/miniz-3.1.1/miniz.h"
#include <cstdio>
int main(int argc,char**argv){try{
 if(argc!=3)return 2;SDL_SetHint(SDL_HINT_VIDEO_DRIVER,"offscreen");if(!SDL_Init(SDL_INIT_VIDEO))throw std::runtime_error(SDL_GetError());
 auto* device=SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV,false,"vulkan");if(!device)throw std::runtime_error(SDL_GetError());
 {alpha::publicity::PauseMenu pause(device,argv[1]);pause.menu.open(true);auto* commands=SDL_AcquireGPUCommandBuffer(device);auto* image=pause.draw(commands);SDL_SubmitGPUCommandBuffer(commands);
  SDL_GPUTransferBufferCreateInfo info{};info.usage=SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;info.size=1920*1080*4;auto* transfer=SDL_CreateGPUTransferBuffer(device,&info);
  commands=SDL_AcquireGPUCommandBuffer(device);auto* copy=SDL_BeginGPUCopyPass(commands);SDL_GPUTextureRegion from{};from.texture=image;from.w=1920;from.h=1080;from.d=1;SDL_GPUTextureTransferInfo to{};to.transfer_buffer=transfer;to.pixels_per_row=1920;to.rows_per_layer=1080;SDL_DownloadFromGPUTexture(copy,&from,&to);SDL_EndGPUCopyPass(copy);auto* fence=SDL_SubmitGPUCommandBufferAndAcquireFence(commands);if(!SDL_WaitForGPUFences(device,true,&fence,1))throw std::runtime_error(SDL_GetError());
  auto* pixels=SDL_MapGPUTransferBuffer(device,transfer,false);size_t bytes=0;auto* png=tdefl_write_image_to_png_file_in_memory(pixels,1920,1080,4,&bytes);if(!png)throw std::runtime_error("PNG encoding failed");std::ofstream out(argv[2],std::ios::binary);out.write(static_cast<const char*>(png),bytes);mz_free(png);SDL_UnmapGPUTransferBuffer(device,transfer);SDL_ReleaseGPUFence(device,fence);SDL_ReleaseGPUTransferBuffer(device,transfer);
  pause.menu.key(rhk::ui::Key::Accept);if(pause.menu.is_open())throw std::runtime_error("Resume failed");
  pause.menu.open(true);pause.menu.select(4);pause.menu.key(rhk::ui::Key::Accept);if(!pause.reset||pause.menu.is_open())throw std::runtime_error("Restart failed");
  pause.menu.open(true);pause.menu.select(5);pause.menu.key(rhk::ui::Key::Accept);if(!pause.exit)throw std::runtime_error("Return to selector failed");
  SDL_WaitForGPUIdle(device);
 }
 SDL_DestroyGPUDevice(device);SDL_Quit();puts("PUBLICITY_PAUSE_MENU passed=1 resume=1 restart=1 return_to_selector=1 native_gpu_ui_texture=1");return 0;
}catch(const std::exception&e){fprintf(stderr,"%s\n",e.what());return 1;}}
