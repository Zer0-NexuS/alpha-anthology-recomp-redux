// Exercise real menu actions, persisted settings and a rejected driver change.
#include "../src/publicity/pause_menu.h"
#include "../src/control_catalog.h"
#include "../third_party/libchdr/deps/miniz-3.1.1/miniz.h"
#include <cstdio>
static void require(bool value,const char* error){if(!value)throw std::runtime_error(error);}
static void screenshot(SDL_GPUDevice* device,alpha::publicity::PauseMenu& pause,const std::filesystem::path& path){
 auto* commands=SDL_AcquireGPUCommandBuffer(device);auto* image=pause.draw(commands);require(SDL_SubmitGPUCommandBuffer(commands),SDL_GetError());
 SDL_GPUTransferBufferCreateInfo info{};info.usage=SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;info.size=1920*1080*4;auto* transfer=SDL_CreateGPUTransferBuffer(device,&info);require(transfer,SDL_GetError());
 commands=SDL_AcquireGPUCommandBuffer(device);auto* copy=SDL_BeginGPUCopyPass(commands);SDL_GPUTextureRegion from{};from.texture=image;from.w=1920;from.h=1080;from.d=1;SDL_GPUTextureTransferInfo to{};to.transfer_buffer=transfer;to.pixels_per_row=1920;to.rows_per_layer=1080;SDL_DownloadFromGPUTexture(copy,&from,&to);SDL_EndGPUCopyPass(copy);auto* fence=SDL_SubmitGPUCommandBufferAndAcquireFence(commands);require(fence&&SDL_WaitForGPUFences(device,true,&fence,1),SDL_GetError());
 auto* pixels=SDL_MapGPUTransferBuffer(device,transfer,false);require(pixels,SDL_GetError());size_t bytes=0;auto* png=tdefl_write_image_to_png_file_in_memory(pixels,1920,1080,4,&bytes);require(png,"PNG encoding failed");std::ofstream out(path,std::ios::binary);out.write(static_cast<const char*>(png),bytes);mz_free(png);SDL_UnmapGPUTransferBuffer(device,transfer);SDL_ReleaseGPUFence(device,fence);SDL_ReleaseGPUTransferBuffer(device,transfer);require(bool(out),"Screenshot write failed");
}
int main(int argc,char**argv){try{
 if(argc!=3)return 2;const std::filesystem::path folder=argv[2];std::filesystem::create_directories(folder/"preferences");
 SDL_SetHint(SDL_HINT_VIDEO_DRIVER,"offscreen");require(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD),SDL_GetError());
 auto* device=SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV,false,"vulkan");require(device,SDL_GetError());
 {alpha::publicity::PauseMenu pause(device,argv[1]);alpha::PresentationOptions options;bool fps=false,reject=false;unsigned applied=0;rhk::ui::InputMapper input(alpha::controlActions());
  pause.configure(options,&input,folder/"preferences",[&]{if(reject)throw std::runtime_error("TEST: present mode rejected");++applied;},&fps);
  auto change=[&](int row,rhk::ui::Key key=rhk::ui::Key::Accept){pause.menu.select(row);pause.menu.key(key);};
  pause.menu.open(true);screenshot(device,pause,folder/"Pause.png");change(1);require(pause.menu.page()=="video","Video page failed");
  change(0);require(options.original,"4:3 selection failed");change(3);require(options.integerPixels,"Integer setting failed");change(0);require(!options.original&&!options.integerPixels,"16:9 must clear integer mode");change(3);require(!options.integerPixels,"Disabled integer row changed settings");
  for(unsigned i=0;i<5;i++){auto before=unsigned(options.filter);change(1);require(unsigned(options.filter)==(before+1)%5,"Filter choice mapping failed");}
  options.filter=alpha::VideoFilter::Sharp;change(2);require(options.scanlines==40,"CRT intensity failed");change(5);require(!options.vsync,"VSync selection failed");
  auto saved=options;reject=true;change(5);require(options==saved,"Rejected GPU setting did not roll back");require(pause.menu.notice().find("rejected")!=std::string::npos,"Missing rejected-setting notice");reject=false;pause.menu.clear_notice();
  screenshot(device,pause,folder/"Video_Options.png");pause.menu.back();change(2);require(pause.menu.page()=="audio","Audio page failed");change(0,rhk::ui::Key::Left);change(1);change(2);require(options.volume==95&&options.muted&&options.mono,"Audio settings failed");screenshot(device,pause,folder/"Audio_Options.png");
  std::ifstream file(folder/"preferences/publicity-settings.ini");std::string text((std::istreambuf_iterator<char>(file)),{});require(alpha::PresentationOptions::decode(text)==options,"Settings do not survive reload");
  pause.menu.back();change(3);require(pause.menu.page()=="controls","Controls page failed");change(0);change(1);require(pause.menu.page()=="binding","Binding page failed");change(0);SDL_Event released{};require(input.event(released)==rhk::ui::InputEvent::Capturing,"Capture did not arm after release");SDL_Event event{};event.type=SDL_EVENT_KEY_DOWN;event.key.scancode=SDL_SCANCODE_N;require(input.event(event)==rhk::ui::InputEvent::Changed,"Binding capture failed");std::string error;require(input.save(folder/"preferences/controllers.ini",error),"Controller save failed");rhk::ui::InputMapper reloaded(alpha::controlActions());require(reloaded.load(folder/"preferences/controllers.ini",error)&&reloaded.key(1,0)==SDL_SCANCODE_N,"P2 binding did not survive reload");pause.menu.back();screenshot(device,pause,folder/"Controls.png");
  pause.menu.open(true);change(0);require(!pause.menu.is_open(),"Resume failed");pause.menu.open(true);change(4);require(pause.reset&&!pause.menu.is_open(),"Restart failed");pause.menu.open(true);change(5);require(pause.exit,"Return to selector failed");require(applied>=13,"Options did not apply");
  // The selector uses this same production page without a child GPU device.
  auto selectorOptions=options;bool selectorSaved=false;auto selectorPage=alpha::publicity::optionsPage(true,selectorOptions,[&]{std::string e;require(rhk::ui::atomic_write(folder/"preferences/publicity-settings.ini",selectorOptions.encode(),e),"Selector save failed");selectorSaved=true;},[](std::string error){throw std::runtime_error(error);});
  auto selected=std::find_if(selectorPage.rows.begin(),selectorPage.rows.end(),[](const auto&r){return r.id=="filter";});require(selected!=selectorPage.rows.end(),"Selector filter missing");selected->adjust(1);
  std::ifstream childFile(folder/"preferences/publicity-settings.ini");std::string childText((std::istreambuf_iterator<char>(childFile)),{});require(selectorSaved&&alpha::PresentationOptions::decode(childText)==selectorOptions&&selectorOptions.filter==alpha::VideoFilter::CRT,"Selector and child settings differ");SDL_WaitForGPUIdle(device);
 }
 SDL_DestroyGPUDevice(device);SDL_Quit();puts("PUBLICITY_OPTIONS passed=1 aspect=1 filters=5 persistence=1 rejected_driver_rollback=1 audio=1 p2_remap=1 selector_child_settings=1 resume=1 restart=1 return_to_selector=1");return 0;
}catch(const std::exception&e){fprintf(stderr,"%s\n",e.what());return 1;}}
