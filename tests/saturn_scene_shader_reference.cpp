// QA only: evaluate the current embedded compositor policy on live resources.
// The Windows player never links this CPU shader evaluator.
#define ALPHA_COMPOSITION_LIBRARY
#include "saturn_composition_shader.cpp"
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <zlib.h>
#include "gpu_capture.h"
#include "gpu_frame.h"
extern "C" {
#include "runtime_diagnostics.h"
#include "retail_stage_view.h"
#include "disc.h"
}
#include "saturn_developer_graphics.h"
namespace {
struct SceneReference {
 DeveloperGraphics graphics;
 alpha::saturn::GpuFrame displayed;
 bool presented=false;
 static int accept(void *userdata,void *frame){
  try{
   auto& state=*static_cast<SceneReference*>(userdata);
   auto& f=*static_cast<alpha::saturn::GpuFrame*>(frame);
   state.graphics.accept(f);
   if(f.readback){
    f.feedback.resize(262144);
    for(unsigned bank=0;bank<2;++bank)for(unsigned n=0;n<131072;++n){const auto *p=state.graphics.source->vdp1_fb[bank]+n*2;f.feedback[bank*131072+n]=(unsigned(p[0])<<8)|p[1];}
   }
   if(f.present){state.displayed.params=f.params;state.displayed.backgrounds=f.backgrounds;state.displayed.palette=f.palette;state.displayed.width=f.width;state.displayed.height=f.height;state.displayed.field=f.field;state.presented=true;}
   return 1;
  }catch(const std::exception& e){std::fprintf(stderr,"QA_CAPTURE_ERROR %s\n",e.what());return 0;}
 }
};
std::unique_ptr<SceneReference> live;
void musicTrace(const saturn *s){
 if(!std::getenv("ALPHA_MUSIC_TRACE"))return;
 static unsigned previousLba=~0u;const auto *fs=static_cast<const iso_fs*>(s->cd.iso);
 if(s->cd.playing&&!s->cd.cdda_play&&fs&&s->cd.fad>=150u)for(int i=0;i<fs->nentries;++i){const auto& e=fs->entries[i];if(std::strstr(e.path,".MUS")&&s->cd.fad-150u>=e.lba&&s->cd.fad-150u<e.lba+(e.size+2047u)/2048u){if(previousLba!=e.lba){previousLba=e.lba;std::fprintf(stderr,"QA_MUSIC_STREAM field=%llu path=%s fad=%u slots=%d,%d outputs=%d,%d\n",(unsigned long long)s->frames,e.path,s->cd.fad,s->scsp_slot[14].active,s->scsp_slot[15].active,s->scsp_slot[14].output,s->scsp_slot[15].output);}break;}}
}
}
extern "C" int alpha_saturn_qa_configure(alpha_saturn_runtime *r){live=std::make_unique<SceneReference>();return alpha_saturn_gpu_configure(r,live.get(),SceneReference::accept);}
extern "C" int alpha_saturn_qa_step(alpha_saturn_runtime *r){int present=0;if(!alpha_saturn_step_paced(r,&present))return 0;if(present&&!alpha_saturn_gpu_present(r))return 0;musicTrace(static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r)));return 1;}
extern "C" int alpha_saturn_source_frame(alpha_saturn_runtime *r,uint32_t *out,size_t count,int *width,int *height){
 if(!live||!out||!width||!height)return 0;
 const auto *m=static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r));auto copy=std::make_unique<saturn>(*m);
 std::memcpy(copy->vdp1_fb,live->graphics.source->vdp1_fb,sizeof(copy->vdp1_fb));std::memcpy(copy->vdp1_meshfb,live->graphics.source->vdp1_meshfb,sizeof(copy->vdp1_meshfb));
 int w,h;vdp2_display_size(copy.get(),&w,&h);if(w<1||h<1||count<size_t(w)*h)return 0;
 vdp2_render(copy.get(),out,w,h,0);*width=w;*height=h;return 1;
}
extern "C" int alpha_saturn_frame(alpha_saturn_runtime *r,uint32_t *out,size_t count,int *width,int *height){
 if(!live||!live->presented||!out||!width||!height)return 0;
 const auto& f=live->displayed;const auto *s=static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r));
 if(f.backgrounds.size()!=sizeof(v2ram)||f.palette.size()!=sizeof(cram)||count<size_t(f.width)*f.height)return 0;
 regs=f.params;std::memcpy(v2ram.data(),f.backgrounds.data(),sizeof(v2ram));std::memcpy(cram.data(),f.palette.data(),sizeof(cram));
 for(unsigned bank=0;bank<2;++bank)for(unsigned n=0;n<131072;++n){const auto *p=live->graphics.native->vdp1_fb[bank]+n*2,*m=live->graphics.native->vdp1_meshfb[bank]+n*2;fb[bank*131072+n]=(uint(p[0])<<8)|p[1];meshfb[bank*131072+n]=(uint(m[0])<<8)|m[1];}
 if(const char *dir=std::getenv("ALPHA_QA_SHADER_SNAPSHOTS")){
  std::filesystem::create_directories(dir);char name[192];std::snprintf(name,sizeof(name),"%llu-%08x-%u.av2.gz",(unsigned long long)f.field,alpha_saturn_stage_fingerprint(s),f.width);const auto path=std::filesystem::path(dir)/name;
  gzFile file=gzopen(path.string().c_str(),"wb1");if(!file)std::abort();
  const std::array<uint,4> header{f.width,f.height,uint(f.field),alpha_saturn_stage_fingerprint(s)};
  if(gzwrite(file,"AQASHD01",8)!=8||gzwrite(file,header.data(),sizeof(header))!=sizeof(header)||gzwrite(file,regs.data(),sizeof(regs))!=sizeof(regs)||gzwrite(file,v2ram.data(),sizeof(v2ram))!=sizeof(v2ram)||gzwrite(file,cram.data(),sizeof(cram))!=sizeof(cram)||gzwrite(file,fb.data(),sizeof(fb))!=sizeof(fb)||gzwrite(file,meshfb.data(),sizeof(meshfb))!=sizeof(meshfb)||gzclose(file)!=Z_OK)std::abort();
 }
 scanout.width=f.width;scanout.pixels.resize(size_t(f.width)*f.height);
 for(unsigned y=0;y<f.height;++y)for(unsigned x=0;x<f.width;++x){rotation_bank=0;hlsl_compose(uint3(x,y,0));out[size_t(y)*f.width+x]=argb(scanout.pixels[size_t(y)*f.width+x].rgb);}
 *width=f.width;*height=f.height;return 1;
}
