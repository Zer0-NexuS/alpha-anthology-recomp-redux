// Offline original VDP1 replay + independent compositor versus literal HLSL.
// Graphics-only snapshots are never resumed as CPU execution states.
#define ALPHA_COMPOSITION_LIBRARY
#include "saturn_composition_shader.cpp"
extern "C" {
#include "canvas_composite.h"
#include "scene_layout.h"
#include "vulkan_renderer.h"
}
#include <memory>
static void ppm(const std::string& path,const std::vector<uint>& image,unsigned w){std::ofstream out(path,std::ios::binary);out<<"P6\n"<<w<<" 224\n255\n";for(auto c:image){char b[]{char(c>>16),char(c>>8),char(c)};out.write(b,3);}if(!out)throw std::runtime_error("Cannot save reference preview");}
int main(int argc,char **argv){
 if(argc<2)return 2;uint64_t compared=0,different=0,centreChanges=0,marginPixels=0;unsigned cases=0,identityChecks=0;
 const bool preview=std::string(argv[1])=="--preview";
 for(int file=preview?2:1;file<argc;++file){
  const std::string path=argv[file];auto s=std::make_unique<saturn>();std::ifstream machine(path+".render",std::ios::binary),input(path+".v2",std::ios::binary);machine.read(reinterpret_cast<char*>(s.get()),sizeof(*s));char magic[8];input.read(magic,8);input.read(reinterpret_cast<char*>(regs.data()),sizeof(regs));input.read(reinterpret_cast<char*>(v2ram.data()),sizeof(v2ram));input.read(reinterpret_cast<char*>(cram.data()),sizeof(cram));if(!machine||!input||std::memcmp(magic,"AV2SNAP1",8))return 2;
  if(!preview){if(alpha_saturn_scene_layout(s.get(),512,0)!=ALPHA_SCENE_TITLE||alpha_saturn_scene_layout(s.get(),384,0)||alpha_saturn_scene_layout(s.get(),512,1))return 3;identityChecks+=3;s->vdp2_vram[0x1a000]^=1;if(alpha_saturn_scene_layout(s.get(),512,0))return 3;++identityChecks;s->vdp2_vram[0x1a000]^=1;}
  const unsigned width=regs[256],sw=regs[786],origin=regs[784];if(width!=512||(!preview&&(sw!=352||origin!=80)))return 2;
  // Replay only the bounded command list into the original visible bank.
  // No CPU loop, scheduler, sound, BIOS or disc operation is executed here.
  s->cur=nullptr;vdp1_gpu_bind(s.get(),nullptr);unsigned display=regs[258]&1u;s->fb_draw=display;std::memset(s->vdp1_fb,0,sizeof(s->vdp1_fb));std::memset(s->vdp1_meshfb,0,sizeof(s->vdp1_meshfb));vdp1_execute(s.get());s->fb_draw=display^1u;
  for(unsigned bank=0;bank<2;++bank)for(unsigned y=0;y<256;++y){std::array<uint8_t,1024> original{},mesh{};std::memcpy(original.data(),s->vdp1_fb[bank]+y*1024,1024);std::memcpy(mesh.data(),s->vdp1_meshfb[bank]+y*1024,1024);std::memset(s->vdp1_fb[bank]+y*1024,0,1024);std::memset(s->vdp1_meshfb[bank]+y*1024,0,1024);if(y>=224)continue;std::memcpy(s->vdp1_fb[bank]+y*1024+origin*2,original.data(),sw*2);std::memcpy(s->vdp1_meshfb[bank]+y*1024+origin*2,mesh.data(),sw*2);}
  for(unsigned bank=0;bank<2;++bank)for(unsigned at=0;at<131072;++at){fb[bank*131072+at]=(uint(s->vdp1_fb[bank][at*2])<<8)|s->vdp1_fb[bank][at*2+1];meshfb[bank*131072+at]=(uint(s->vdp1_meshfb[bank][at*2])<<8)|s->vdp1_meshfb[bank][at*2+1];}
  s->layer_mask=0x3f;s->layer_lock=1;s->vdp2_vram_epoch+=1000000u*file;s->cram_epoch+=1000000u*file;std::vector<uint> expected(width*224),strip(sw*224),before(width*224),after(width*224);alpha_saturn_canvas_composite(s.get(),expected.data(),width,224,0,origin,0,file);
  // Independent backing-only source columns determine the intended new
  // margins. Foreground plates, sprites and glyphs retain centre geometry.
  s->layer_mask=2;vdp2_render(s.get(),strip.data(),sw,224,0);s->layer_mask=0x3f;
  if(preview)if(auto *mask=std::getenv("ALPHA_PREVIEW_LAYER"))regs[260]=unsigned(std::strtoul(mask,nullptr,0));
  scanout.width=width;scanout.pixels.resize(width*224);for(unsigned mode=0;mode<2;++mode){regs[789]=mode?(preview?alpha_saturn_scene_layout(s.get(),width,regs[788]!=0):1):0;for(unsigned y=0;y<224;++y)for(unsigned x=0;x<width;++x){rotation_bank=0;hlsl_compose(uint3(x,y,0));(mode?after:before)[y*width+x]=argb(scanout.pixels[y*width+x].rgb);}}
  if(preview){ppm(path+".preview.ppm",after,width);std::fprintf(stderr,"SCENE_PREVIEW path=%s source=%u width=%u layout=%u bgon=%04x\n",path.c_str(),sw,width,regs[789],s->vdp2_reg[0x20/2]);continue;}
  for(unsigned y=0;y<224;++y)for(unsigned x=0;x<width;++x){bool outside=x<origin||x>=origin+sw;uint want=outside?strip[y*sw+(x<origin?0:sw-1)]:expected[y*width+x],actual=after[y*width+x];++compared;unsigned error=0;for(unsigned shift:{0u,8u,16u})error=std::max(error,unsigned(std::abs(int((want>>shift)&255)-int((actual>>shift)&255))));if(error>1){if(different<5)std::fprintf(stderr,"SCENE_PIXEL x=%u y=%u got=%08x want=%08x\n",x,y,actual,want);++different;}if(outside)++marginPixels;else centreChanges+=actual!=before[y*width+x];}
  ppm(path+".before.ppm",before,width);ppm(path+".after.ppm",after,width);++cases;
  std::ofstream replay(path+".shader-input",std::ios::binary);replay.write("ANATSN01",8);std::array<uint,4> header{width,224,0,0};replay.write(reinterpret_cast<const char*>(header.data()),sizeof(header));for(auto bytes:{std::pair<const void*,std::size_t>{regs.data(),sizeof(regs)},{v2ram.data(),sizeof(v2ram)},{cram.data(),sizeof(cram)},{fb.data(),sizeof(fb)},{meshfb.data(),sizeof(meshfb)},{after.data(),after.size()*4}})replay.write(static_cast<const char*>(bytes.first),bytes.second);if(!replay)return 2;
 }
 if(preview)return 0;
 std::printf("{\"passed\":%s,\"title_cases\":%u,\"pixel_comparisons\":%llu,\"differences_above_one\":%llu,\"unchanged_centre_errors\":%llu,\"new_margin_pixels\":%llu,\"identity_checks\":%u,\"windows_gpu_execution\":false,\"scope\":\"Literal shader versus independent original sprite replay/compositor; authored centre unchanged, backing-only margins\"}\n",!different&&!centreChanges?"true":"false",cases,(unsigned long long)compared,(unsigned long long)different,(unsigned long long)centreChanges,(unsigned long long)marginPixels,identityChecks);return different||centreChanges?1:0;
}
