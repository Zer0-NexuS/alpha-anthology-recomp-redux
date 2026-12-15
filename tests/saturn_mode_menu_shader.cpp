// Graphics-only original VDP1 replay and independent C composition.
// This developer test and its CPU renderer are never linked into the player.
#define ALPHA_COMPOSITION_LIBRARY
#include "saturn_composition_shader.cpp"
extern "C" {
#include "scene_layout.h"
#include "vulkan_renderer.h"
void alpha_saturn_mode_reference(saturn *,uint32_t *,int,int,int,int,int,uint64_t);
}
#include <memory>
static void ppm(const std::string& path,const std::vector<uint>& image,unsigned w){std::ofstream out(path,std::ios::binary);out<<"P6\n"<<w<<" 224\n255\n";for(auto c:image){char b[]{char(c>>16),char(c>>8),char(c)};out.write(b,3);}if(!out)throw std::runtime_error("Cannot save mode-menu reference");}
int main(int argc,char **argv){
 if(argc<2)return 2;uint64_t compared=0,different=0,identityChecks=0;unsigned cases=0;
 for(int file=1;file<argc;++file){
  const std::string path=argv[file];auto s=std::make_unique<saturn>();std::ifstream machine(path+".render",std::ios::binary),input(path+".v2",std::ios::binary);machine.read(reinterpret_cast<char*>(s.get()),sizeof(*s));char magic[8];input.read(magic,8);input.read(reinterpret_cast<char*>(regs.data()),sizeof(regs));input.read(reinterpret_cast<char*>(v2ram.data()),sizeof(v2ram));input.read(reinterpret_cast<char*>(cram.data()),sizeof(cram));if(!machine||!input||std::memcmp(magic,"AV2SNAP1",8))return 2;
  if(alpha_saturn_scene_layout(s.get(),512,0)!=ALPHA_SCENE_MODE_MENU||alpha_saturn_scene_layout(s.get(),384,0)||alpha_saturn_scene_layout(s.get(),512,1))return 3;identityChecks+=3;
  s->vdp2_vram[0x40000]^=1;if(alpha_saturn_scene_layout(s.get(),512,0))return 3;++identityChecks;s->vdp2_vram[0x40000]^=1;
  s->vdp2_vram[0x40000+192]^=1;if(alpha_saturn_scene_layout(s.get(),512,0)!=ALPHA_SCENE_MODE_MENU)return 3;++identityChecks;s->vdp2_vram[0x40000+192]^=1;
  // Reconstruct the same original foreground for both background policies.
  // All mode-menu glyphs and panels are inside this authored source region.
  const unsigned sw=regs[786];if(sw!=352||regs[784]!=80)return 2;
  s->cur=nullptr;vdp1_gpu_bind(s.get(),nullptr);unsigned display=regs[258]&1u;s->fb_draw=display;std::memset(s->vdp1_fb,0,sizeof(s->vdp1_fb));std::memset(s->vdp1_meshfb,0,sizeof(s->vdp1_meshfb));vdp1_execute(s.get());s->fb_draw=display^1u;
  const auto foreground=std::make_unique<saturn>(*s);
  for(unsigned width:{512u,384u,512u}){
   const unsigned origin=(width-sw)/2;std::memcpy(s->vdp1_fb,foreground->vdp1_fb,sizeof(s->vdp1_fb));std::memcpy(s->vdp1_meshfb,foreground->vdp1_meshfb,sizeof(s->vdp1_meshfb));
   for(unsigned bank=0;bank<2;++bank)for(unsigned y=0;y<256;++y){std::array<uint8_t,1024> original{},mesh{};std::memcpy(original.data(),s->vdp1_fb[bank]+y*1024,1024);std::memcpy(mesh.data(),s->vdp1_meshfb[bank]+y*1024,1024);std::memset(s->vdp1_fb[bank]+y*1024,0,1024);std::memset(s->vdp1_meshfb[bank]+y*1024,0,1024);if(y>=224)continue;std::memcpy(s->vdp1_fb[bank]+y*1024+origin*2,original.data(),sw*2);std::memcpy(s->vdp1_meshfb[bank]+y*1024+origin*2,mesh.data(),sw*2);}
   for(unsigned bank=0;bank<2;++bank)for(unsigned at=0;at<131072;++at){fb[bank*131072+at]=(uint(s->vdp1_fb[bank][at*2])<<8)|s->vdp1_fb[bank][at*2+1];meshfb[bank*131072+at]=(uint(s->vdp1_meshfb[bank][at*2])<<8)|s->vdp1_meshfb[bank][at*2+1];}
   regs[256]=width;regs[784]=origin;regs[789]=alpha_saturn_scene_layout(s.get(),width,0);scanout.width=width;scanout.pixels.resize(width*224);std::vector<uint> before(width*224),after(width*224),expected(width*224);
   for(unsigned mode=0;mode<2;++mode){regs[789]=mode?alpha_saturn_scene_layout(s.get(),width,0):0;for(unsigned y=0;y<224;++y)for(unsigned x=0;x<width;++x){rotation_bank=0;hlsl_compose(uint3(x,y,0));(mode?after:before)[y*width+x]=argb(scanout.pixels[y*width+x].rgb);}}
   // Independently bake the specified uniform background crop into temporary
   // reference VRAM. The original C compositor handles palettes, clipping,
   // sprites, priority and colour calculation, without this HLSL remapper.
   auto ref=std::make_unique<saturn>(*s);ref->layer_mask=0x3f;ref->layer_lock=1;ref->vdp2_vram_epoch+=1000000u*file+width;ref->cram_epoch+=1000000u*file+width;
   if(width==512){const auto original=std::make_unique<saturn>(*s);for(unsigned y=0;y<224;++y)for(unsigned x=0;x<512;x+=2){unsigned sy=17+y*3/4,sx0=x*3/4,sx1=(x+1)*3/4;auto sample=[&](unsigned sx){uint8_t b=original->vdp2_vram[0x40000+sy*256+sx/2];return (sx&1)?b&15u:b>>4;};ref->vdp2_vram[0x40000+y*256+x/2]=uint8_t((sample(sx0)<<4)|sample(sx1));}ref->vdp2_reg[0x70/2]=uint16_t(origin);}
   alpha_saturn_mode_reference(ref.get(),expected.data(),width,224,0,origin,0,uint64_t(file)*10000+width);
   for(unsigned y=0;y<224;++y)for(unsigned x=0;x<width;++x){uint want=expected[y*width+x],actual=after[y*width+x];++compared;unsigned error=0;for(unsigned shift:{0u,8u,16u})error=std::max(error,unsigned(std::abs(int((want>>shift)&255)-int((actual>>shift)&255))));if(error>1){if(different<6)std::fprintf(stderr,"MODE_PIXEL width=%u x=%u y=%u got=%08x want=%08x\n",width,x,y,actual,want);++different;}if(width==384&&actual!=before[y*width+x])return 4;}
   if(width==512){ppm(path+".mode-before.ppm",before,width);ppm(path+".mode-after.ppm",after,width);std::ofstream replay(path+".mode-shader-input",std::ios::binary);replay.write("ANATSN01",8);std::array<uint,4> header{width,224,0,0};replay.write(reinterpret_cast<const char*>(header.data()),sizeof(header));for(auto bytes:{std::pair<const void*,std::size_t>{regs.data(),sizeof(regs)},{v2ram.data(),sizeof(v2ram)},{cram.data(),sizeof(cram)},{fb.data(),sizeof(fb)},{meshfb.data(),sizeof(meshfb)},{after.data(),after.size()*4}})replay.write(static_cast<const char*>(bytes.first),bytes.second);if(!replay)return 2;}
   ++cases;
  }
 }
 std::printf("{\"passed\":%s,\"format_cases\":%u,\"pixel_comparisons\":%llu,\"differences_above_one\":%llu,\"identity_checks\":%llu,\"normal_format_unchanged\":true,\"foreground_geometry_unchanged\":true,\"windows_gpu_execution\":false,\"scope\":\"Background-only uniform zoom versus independently prebaked reference bitmap and original C composition, 512/384/512\"}\n",different?"false":"true",cases,(unsigned long long)compared,(unsigned long long)different,(unsigned long long)identityChecks);return different?1:0;
}
