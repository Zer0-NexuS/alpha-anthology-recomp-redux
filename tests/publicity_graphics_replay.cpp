// Offline, graphics-only GPU replay. Never linked into a Windows player.
#define SDL_MAIN_HANDLED
#include "../src/publicity/game_data.h"
#include "../src/widescreen_travel.h"
#include "../src/widescreen_projection.h"
#include "../third_party/cps2recomp/fight/wide_ends.h"
#include "../third_party/publicity-cps2recomp/runtime/state.h"
#include "../third_party/publicity-cps2recomp/port/gpu_picture.h"
#include <SDL3/SDL_main.h>
#include <cstdio>
namespace fs=std::filesystem;
static_assert(sizeof(cps2recomp::native_video::ObjectTile)==28&&sizeof(cps2recomp::native_video::Layers)==38,"Private graphics fixture ABI changed");
static int recordedObjectShift[256];
static int objectShift(uint32_t,uint16_t,int entry){return recordedObjectShift[entry&255];}
static void capture(SDL_GPUDevice* device,SDL_GPUTexture* texture,unsigned width,const fs::path& path){
 SDL_GPUTransferBufferCreateInfo info{};info.usage=SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;info.size=width*224*4;
 auto* transfer=SDL_CreateGPUTransferBuffer(device,&info);if(!transfer)throw std::runtime_error(SDL_GetError());
 auto* commands=SDL_AcquireGPUCommandBuffer(device);auto* pass=SDL_BeginGPUCopyPass(commands);
 SDL_GPUTextureRegion from{};from.texture=texture;from.w=width;from.h=224;from.d=1;
 SDL_GPUTextureTransferInfo to{};to.transfer_buffer=transfer;to.pixels_per_row=width;to.rows_per_layer=224;
 SDL_DownloadFromGPUTexture(pass,&from,&to);SDL_EndGPUCopyPass(pass);
 auto* fence=SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
 if(!fence||!SDL_WaitForGPUFences(device,true,&fence,1))throw std::runtime_error(SDL_GetError());
 auto* pixels=SDL_MapGPUTransferBuffer(device,transfer,false);if(!pixels)throw std::runtime_error(SDL_GetError());
 size_t count=0;auto* png=tdefl_write_image_to_png_file_in_memory(pixels,width,224,4,&count);if(!png)throw std::runtime_error("PNG failed");
 fs::create_directories(path.parent_path());std::ofstream out(path,std::ios::binary);out.write(static_cast<const char*>(png),count);mz_free(png);
 SDL_UnmapGPUTransferBuffer(device,transfer);SDL_ReleaseGPUFence(device,fence);SDL_ReleaseGPUTransferBuffer(device,transfer);
}
int main(int argc,char**argv){try{
 if(argc<4)return 2;auto rom=alpha::publicity::load(argv[1],false);auto bytes=alpha::publicity::file(argv[2]);cps2recomp::Archive ar(bytes,false);
 uint64_t magic;ar.Pod(magic);if(magic!=0x3146524743504141ull)throw std::runtime_error("Wrong graphics record format");
 int inputs[4];ar.Pod(inputs);cps2recomp::NativeVideo::FrameData frame;
 ar.Pod(frame.options.side);ar.Pod(frame.options.scroll);uint8_t enable[3];ar.Pod(enable);
 cps2recomp::native_video::Raster raster;raster.SetCps1(enable);raster.SetGraphics(rom.graphics.data(),rom.graphics.size());raster.Serialize(ar);
 std::vector<uint8_t> video(0x30000);ar.Bytes(video.data(),video.size());cps2recomp::native_video::Layers layers[224];ar.Pod(layers);
 std::vector<cps2recomp::NativeVideo::FrameEvent> events;std::vector<cps2recomp::native_video::PaletteUpload> uploads;ar.Vec(events);ar.Vec(uploads);
 std::vector<cps2recomp::native_video::TileOverride> overrides[224];for(auto& row:overrides)ar.Vec(row);
 if(!ar.Ok()||!ar.AtEnd())throw std::runtime_error("Incomplete graphics record");
 frame.raster=&raster;frame.video=video.data();frame.layers=layers;frame.events=&events;frame.uploads=&uploads;frame.overrides=overrides;
 if(fs::exists(std::string(argv[2])+".options")){
  auto policy=alpha::publicity::file(std::string(argv[2])+".options",4);uint32_t bits=0;if(policy.size()!=4)throw std::runtime_error("Wrong viewport policy");std::memcpy(&bits,policy.data(),4);if(bits&~15u)throw std::runtime_error("Unknown viewport policy");
  frame.options.outboardMeters=bits&1;frame.options.expandIntroEdges=bits&2;frame.options.solidIntroEdges=bits&4;
  frame.options.fillIntroLeft=bits&8;
 }
 int layer=-1;bool original=false,before=false,reference=false,portraitOnly=false;
 for(int n=4;n<argc;++n){std::string_view flag=argv[n];if(flag=="--layer"&&n+1<argc)layer=std::stoi(argv[++n]);else if(flag=="--original")original=true;else if(flag=="--portrait")portraitOnly=true;else if(flag=="--before")before=true;else if(flag=="--meters")frame.options.outboardMeters=true;else if(flag=="--inboard-meters")frame.options.outboardMeters=false;else if(flag=="--reference")reference=true;else if(flag=="--projected-far")frame.options.scroll[2]=alpha_wide_projected_shift(frame.options.scroll[1],inputs[0]-inputs[1],64,1,2);else throw std::runtime_error("Unknown graphics replay option");}
 const int oldShift=frame.options.scroll[1];int newShift=oldShift;
 if(before){constexpr cps2recomp::wide::Ends ends[]={{7,7},{0,0},{7,7},{0,0},{7,7},{30,30},{0,0},{7,7},{36,36},{36,36},{0,0},{30,30},{30,30}};newShift=cps2recomp::wide::ViewShift(inputs[0],inputs[1],inputs[2],64,ends[inputs[3]]);frame.options.scroll[1]=newShift;}
 if(original){frame.options.side=0;frame.options.outboardMeters=frame.options.expandIntroEdges=frame.options.solidIntroEdges=frame.options.fillIntroLeft=false;for(auto& s:frame.options.scroll)s=0;for(auto& row:overrides)row.clear();newShift=0;}
 if(before||original)for(auto& tile:const_cast<std::vector<cps2recomp::native_video::ObjectTile>&>(raster.Tiles())){
  const auto palette=tile.attributes&31;const bool shadow=palette==31&&tile.entryTile>=0xb7a0&&tile.entryTile<0xb7b0;
  if(palette<0x1a||shadow)tile.shift=static_cast<int16_t>(-newShift);
  if(original){tile.shift=0;tile.x&=0x1ff;}
 }
 if(layer>=0){raster.KeepTiles([](const auto&){return false;});for(auto& l:layers)for(int n=0;n<3;++n)if(n!=layer)l.layerControl&=~enable[n];}
 if(portraitOnly){raster.KeepTiles([](const auto&t){return t.x>=64&&t.x<=176&&t.y>=16&&t.y<=112&&(t.attributes&31)<=1;});for(auto&l:layers)for(int n=0;n<3;++n)l.layerControl&=~enable[n];}
 auto word=[&](unsigned at){at&=0x3ffff;return unsigned(video.at(at))*256+video.at(at+1);};
 std::ofstream rows(fs::path(argv[3]).string()+".rows");
 for(int y=0;y<224;++y){rows<<y;const auto&l=layers[y];for(int n=0;n<3;++n){unsigned s=l.scroll[n][0];if(n==1&&(l.videoControl&1))s+=word(((unsigned(l.rows)*256)&~0x7ffu&0x3ffff)+(((y+16+l.rowOffset)&1023)*2));const int mask=(64<<(3+n))-1;rows<<' '<<((64+int(s))&mask)<<' '<<((y+16+l.scroll[n][1])&mask);}rows<<'\n';}
 if(reference){
  for(const auto& tile:raster.Tiles())recordedObjectShift[tile.entry&255]=tile.shift;
  frame.options.object=objectShift;
  const int width=384+2*frame.options.side;std::vector<uint32_t> image(width*224);
  cps2recomp::NativeVideo::DrawFrame(frame,image.data(),width);for(auto& pixel:image)pixel|=0xff000000;
  size_t bytes=0;auto* png=tdefl_write_image_to_png_file_in_memory(image.data(),width,224,4,&bytes);if(!png)throw std::runtime_error("Reference PNG failed");
  fs::create_directories(fs::path(argv[3]).parent_path());std::ofstream out(argv[3],std::ios::binary);out.write(static_cast<const char*>(png),bytes);mz_free(png);return out?0:1;
 }
 SDL_SetHint(SDL_HINT_VIDEO_DRIVER,"offscreen");if(!SDL_Init(SDL_INIT_VIDEO))throw std::runtime_error(SDL_GetError());
 auto* device=SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV,false,"vulkan");if(!device)throw std::runtime_error(SDL_GetError());
 {port::GpuPicture picture;std::string error;if(!picture.Open(device,rom.graphics.data(),rom.graphics.size(),error))throw std::runtime_error(error);picture.Keep(frame);
  if(!picture.CanDrawKept())throw std::runtime_error("Record rejected by GPU renderer");
  auto* commands=SDL_AcquireGPUCommandBuffer(device);auto* texture=picture.DrawKept(commands,nullptr,false);if(!SDL_SubmitGPUCommandBuffer(commands))throw std::runtime_error(SDL_GetError());
  capture(device,texture,picture.KeptWidth(),argv[3]);SDL_WaitForGPUIdle(device);
 }
 SDL_DestroyGPUDevice(device);SDL_Quit();std::printf("graphics-only GPU replay camera=%d ends=%d/%d stage=%d shift=%d/%d\n",inputs[0],inputs[1],inputs[2],inputs[3],oldShift,newShift);return 0;
}catch(const std::exception&e){std::fprintf(stderr,"%s\n",e.what());return 1;}}
