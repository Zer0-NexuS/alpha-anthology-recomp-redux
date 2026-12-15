// Developer graphics replay: production command geometry, original C texture
// raster, literal composition shader. Never linked into the Windows player.
// Captured graphics are not resumed as a CPU execution state.
#define ALPHA_COMPOSITION_LIBRARY
#include "saturn_composition_shader.cpp"
#include "gpu_capture.h"
#include "gpu_frame.h"
extern "C" {
#include "scene_layout.h"
#include "hud_layout.h"
#include "battle_layout.h"
#include "background_travel.h"
}
#include <memory>
#include <string>
struct Capture {
 std::vector<alpha::saturn::GpuBatch> batches;
 static int submit(void *p,void *frame){auto& c=*static_cast<Capture*>(p);auto& f=*static_cast<alpha::saturn::GpuFrame*>(frame);if(f.readback)return 0;for(auto& b:f.batches)c.batches.push_back(std::move(b));return 1;}
};
static void raster(saturn *s,const saturn_vk_vdp1_op& op){
 if(op.target>1)throw std::runtime_error("Invalid target bank");
 auto *colour=s->vdp1_fb[op.target],*mesh=s->vdp1_meshfb[op.target];
 if(op.kind==SATURN_VK_VDP1_QUAD||op.kind==SATURN_VK_VDP1_LINE){
  unsigned role=(op.flip>>20)&15u;
  if(role&&role<ALPHA_HUD_SUPER_LEFT)throw std::runtime_error("HUD-specialized texture replay is outside this scene check");
  alpha_saturn_canvas_raster(s,colour,mesh,&op);
 }else if(op.kind==SATURN_VK_VDP1_ERASE){
  for(int y=std::max(0,op.xy[1]);y<=std::min(255,op.xy[3]);++y)for(int x=std::max(0,op.xy[0]);x<std::min(512,op.xy[2]);++x){unsigned at=(y*512+x)*2;colour[at]=op.flat>>8;colour[at+1]=op.flat;mesh[at]=mesh[at+1]=0;}
 }else if(op.kind==SATURN_VK_VDP1_FB_WRITE){
  for(unsigned n=0;n<op.tw;++n){unsigned at=(op.chr+n)&(VDP1_FB_SZ-1);colour[at]=op.flat>>(8*(op.tw-1-n));mesh[at&~1u]=mesh[(at&~1u)+1u]=0;}
 }else throw std::runtime_error("Invalid primitive");
}
int main(int argc,char **argv){
 if(argc<3)return 2;
 const std::string suffix=argv[1];
 for(int n=2;n<argc;++n){
  const std::string path=argv[n];auto original=std::make_unique<saturn>();std::ifstream machine(path+".render",std::ios::binary),input(path+".v2",std::ios::binary);char magic[8];
  machine.read(reinterpret_cast<char*>(original.get()),sizeof(*original));input.read(magic,8);input.read(reinterpret_cast<char*>(regs.data()),sizeof(regs));input.read(reinterpret_cast<char*>(v2ram.data()),sizeof(v2ram));input.read(reinterpret_cast<char*>(cram.data()),sizeof(cram));
  if(!machine||!input||std::memcmp(magic,"AV2SNAP1",8))return 2;
  const auto captured=regs;
  for(unsigned width:{512u,384u}){
   auto s=std::make_unique<saturn>(*original);s->cur=nullptr;s->fb_draw=captured[258]&1u;s->vdp1_show_interp=0;s->vdp1_interp_ready=0;std::memset(s->vdp1_fb,0,sizeof(s->vdp1_fb));std::memset(s->vdp1_meshfb,0,sizeof(s->vdp1_meshfb));
   Capture capture;auto *canvas=alpha_saturn_canvas_create(s.get());if(!canvas)return 2;
   if(!alpha_saturn_canvas_viewport(canvas,width)||!alpha_saturn_canvas_gpu_configure(canvas,&capture,Capture::submit))return 3;
   alpha_saturn_canvas_bind(canvas);vdp1_execute(s.get());if(!alpha_saturn_canvas_gpu_flush(canvas,1))return 3;alpha_saturn_canvas_unbind(canvas);alpha_saturn_canvas_destroy(canvas);
   std::ofstream ops(path+suffix+"-"+std::to_string(width)+".ops.json");ops<<"[";bool first=true;
   for(const auto& batch:capture.batches){
    if(batch.kind==alpha::saturn::GpuBatch::Kind::RestoreNativeFromSource)continue; // Fresh reference banks are empty.
    for(const auto& patch:batch.material){if(patch.offset+patch.bytes.size()>VDP1_VRAM_SZ)return 3;std::memcpy(s->vdp1_vram+patch.offset,patch.bytes.data(),patch.bytes.size());}
    for(const auto& op:batch.native){raster(s.get(),op);if(!first)ops<<',';first=false;ops<<"{\"chr\":"<<op.chr<<",\"colr\":"<<op.colr<<",\"size\":["<<op.tw<<','<<op.th<<"],\"xy\":[";for(unsigned i=0;i<8;++i){if(i)ops<<',';ops<<op.xy[i];}ops<<"],\"words\":[";std::array<uint,25> words;std::memcpy(words.data(),&op,sizeof(op));for(unsigned i=0;i<25;++i){if(i)ops<<',';ops<<words[i];}ops<<"]}";}
   }ops<<"]\n";
   std::ofstream sourceOps(path+suffix+"-"+std::to_string(width)+".source.ops.json");sourceOps<<"[";first=true;
   for(const auto& batch:capture.batches)for(const auto& op:batch.source){
    if(!first)sourceOps<<',';first=false;std::array<uint,25> words;std::memcpy(words.data(),&op,sizeof(op));sourceOps<<'[';
    for(unsigned i=0;i<25;++i){if(i)sourceOps<<',';sourceOps<<words[i];}sourceOps<<']';
   }sourceOps<<"]\n";
   for(unsigned bank=0;bank<2;++bank)for(unsigned i=0;i<131072;++i){fb[bank*131072+i]=(uint(s->vdp1_fb[bank][i*2])<<8)|s->vdp1_fb[bank][i*2+1];meshfb[bank*131072+i]=(uint(s->vdp1_meshfb[bank][i*2])<<8)|s->vdp1_meshfb[bank][i*2+1];}
   regs=captured;regs[256]=width;regs[784]=(width-regs[786])/2;regs[789]=alpha_saturn_scene_layout(s.get(),width,captured[788]!=0);regs[792]=alpha_saturn_far_backdrop(s.get(),width);
   alpha_saturn_background_travel_params(s.get(),width,regs.data());
   // Private composition isolation only; no game state, resources or player
   // code is changed. Keep original priority/transparency within each layer.
   if(const char *mask=std::getenv("ALPHA_DEV_REFERENCE_LAYER_MASK")){
    unsigned value=std::strtoul(mask,nullptr,0);if(value>63u)return 4;
    regs[260]=value;
   }
   // Older compacted graphics fixtures deliberately omit guest work RAM.
   // Their original stage identity is an explicit, separately hashed sidecar.
   std::ifstream identity(path+".stage-id");uint32_t code=0;if(identity>>std::hex>>code)if(alpha_saturn_battle_scene(s.get(),width))alpha_saturn_background_profile_params(code,regs.data());
   if(const char *mask=std::getenv("ALPHA_DEV_REFERENCE_TRAVEL_MASK")){
    unsigned value=std::strtoul(mask,nullptr,0);if(value>15u)return 4;
    for(unsigned layer=1;layer<=3;++layer)if(!(value&(1u<<layer))){regs[794+(layer-1)*2]=0;regs[795+(layer-1)*2]=0;}
   }
   scanout.width=width;scanout.pixels.resize(width*224);std::ofstream out(path+suffix+"-"+std::to_string(width)+".ppm",std::ios::binary);out<<"P6\n"<<width<<" 224\n255\n";
   for(unsigned y=0;y<224;++y)for(unsigned x=0;x<width;++x){rotation_bank=0;hlsl_compose(uint3(x,y,0));auto c=argb(scanout.pixels[y*width+x].rgb);char pixel[]{char(c>>16),char(c>>8),char(c)};out.write(pixel,3);}if(!out)return 3;
   if(std::getenv("ALPHA_COMPILED_REFERENCE")){
    std::ofstream proof(path+suffix+"-"+std::to_string(width)+".shader-input",std::ios::binary);proof.write("ANATSN01",8);std::array<uint,4> header{width,224,0,0};proof.write(reinterpret_cast<const char*>(header.data()),sizeof(header));
    for(auto bytes:{std::pair<const void*,std::size_t>{regs.data(),sizeof(regs)},{v2ram.data(),sizeof(v2ram)},{cram.data(),sizeof(cram)},{fb.data(),sizeof(fb)},{meshfb.data(),sizeof(meshfb)}})proof.write(static_cast<const char*>(bytes.first),bytes.second);
    for(const auto& pixel:scanout.pixels){const uint c=argb(pixel.rgb);proof.write(reinterpret_cast<const char*>(&c),4);}if(!proof)return 3;
   }
   std::printf("NATIVE_SCENE_REFERENCE path=%s width=%u batches=%zu windows_gpu=false\n",path.c_str(),width,capture.batches.size());
  }
 }
}
