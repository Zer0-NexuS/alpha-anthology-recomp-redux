#include "graphics_bridge.h"
#include "native_canvas.h"
#include "scene_contract.h"
extern "C" {
#include <psprecomp/mem.h>
}
#include <cstring>
#include <cstdio>
namespace alpha::max {
GraphicsBridge *GraphicsBridge::active_=nullptr;
const psp_render_backend GraphicsBridge::backend_{"anthology-direct3d11",init,shutdown,setTargetCallback,drawCallback,finishCallback,finishCallback};
GraphicsBridge::GraphicsBridge(Submit submit,Readback readback,std::function<bool()> nativeWide):submit_(std::move(submit)),readback_(std::move(readback)),nativeWide_(std::move(nativeWide)){if(!submit_||!readback_)throw std::runtime_error("MAX GPU transport is incomplete");}
GraphicsBridge::~GraphicsBridge(){if(active_==this){psp_mem_set_vram_observer(nullptr,nullptr);psp_render_select("null");active_=nullptr;}std::fprintf(stderr,"MAX_GPU_BRIDGE batches=%llu primitives=%llu cpu_readback_barriers=%llu cpu_pixel_raster=false\n",(unsigned long long)batches_,(unsigned long long)primitives_,(unsigned long long)cpuReadbacks_);}
void GraphicsBridge::install(){if(active_)throw std::runtime_error("MAX graphics backend already installed");if(psp_render_install(&backend_))throw std::runtime_error("Cannot install MAX Direct3D adapter");active_=this;psp_mem_set_vram_observer(cpuCallback,this);}
int GraphicsBridge::init(int,int){return active_?0:-1;}
void GraphicsBridge::shutdown(){if(active_)active_->flush();}
void GraphicsBridge::setTargetCallback(std::uint32_t a,std::uint32_t stride,int fmt){active_->setTarget(a,stride,fmt);}
void GraphicsBridge::drawCallback(int prim,const psp_vertex *v,int count,const psp_draw_state *s){if(!s)throw std::runtime_error("MAX GPU missing draw state");active_->draw(prim,v,count,*s);}
void GraphicsBridge::finishCallback(){if(active_)active_->flush();}
void GraphicsBridge::cpuCallback(std::uint32_t a,std::uint32_t bytes,int write,void *self){static_cast<GraphicsBridge*>(self)->cpuAccess(a,bytes,write!=0);}
void GraphicsBridge::setTarget(std::uint32_t a,unsigned stride,int fmt){a&=PSP_ADDR_MASK;if(a!=target_||stride!=stride_||unsigned(fmt)!=format_)flush();target_=a;stride_=stride;format_=unsigned(fmt);}
GraphicsBridge::Target& GraphicsBridge::target(){
 if(target_<PSP_VRAM_BASE||target_>=PSP_VRAM_BASE+PSP_VRAM_SIZE||stride_!=512||format_>3)throw std::runtime_error("MAX GPU target differs from the verified layout");
 auto& t=targets_[target_];unsigned height=target_==0x04088000u?224u:272u;
 if(!t.stride){t.stride=stride_;t.width=512;t.height=height;t.format=format_;}
 if(t.stride!=stride_||t.height!=height||t.format!=format_)throw std::runtime_error("MAX GPU target format changed without a memory barrier");
 const unsigned bytes=t.stride*t.height*(t.format==3?4:2);if(!psp_mem_ptr(target_,bytes))throw std::runtime_error("MAX GPU target outside game memory");
 return t;
}
void GraphicsBridge::flush(){
 if(pending_.commands.empty())return;
 preparation_.prepare(pending_);auto& t=targets_.at(pending_.target);++t.revision;t.gpuOwned=true;
 submit_(std::move(pending_));pending_=DrawPacket{};resources_.clear();++batches_;
}
void GraphicsBridge::cpuAccess(std::uint32_t a,unsigned bytes,bool write){
 std::vector<std::uint32_t> overlaps;
 for(const auto& [base,t]:targets_){const std::uint64_t end=std::uint64_t(base)+t.stride*t.height*(t.format==3?4:2);if(std::uint64_t(a)<end&&std::uint64_t(a)+bytes>base)overlaps.push_back(base);}
 if(overlaps.empty())return;flush();
 for(auto base:overlaps){auto& t=targets_.at(base);if(t.gpuOwned&&t.shadow!=t.revision){auto data=readback_(base);unsigned size=t.stride*t.height*(t.format==3?4:2);if(data.size()*4!=size)throw std::runtime_error("MAX GPU memory readback has the wrong size");std::memcpy(psp_mem_ptr(base,size),data.data(),size);t.shadow=t.revision;++cpuReadbacks_;}if(write)t.gpuOwned=false;}
}
unsigned GraphicsBridge::snapshotTexture(const psp_draw_state& s){
 if(!s.tex_enable)return 0;
 if(s.tex_fmt<0||s.tex_fmt>7||s.tex_bw<=0||s.tex_h<=0||s.tex_bw>2048||s.tex_h>512)throw std::runtime_error("MAX GPU texture format is unsupported");
 unsigned bits=s.tex_fmt==4?4:s.tex_fmt==5?8:(s.tex_fmt==3||s.tex_fmt==7)?32:16;
 const unsigned bytes=(unsigned(s.tex_bw)*unsigned(s.tex_h)*bits/8+3)&~3u,address=s.tex_addr&PSP_ADDR_MASK;
 const auto *source=static_cast<const std::uint8_t*>(psp_mem_ptr(address,bytes));if(!source)throw std::runtime_error("MAX GPU texture snapshot outside game memory");
 // Check matching regions directly. Hashing the entire texture first repeated
 // a serial full-buffer scan for every tile, then still compared all bytes.
 // Exact comparison preserves mid-packet texture writes without that scan.
 for(const auto& r:resources_)if(r.address==address&&r.bytes==bytes&&!std::memcmp(source,reinterpret_cast<const std::uint8_t*>(pending_.textures.data())+r.offset,bytes))return r.offset;
 unsigned offset=unsigned(pending_.textures.size()*4);if(std::uint64_t(offset)+bytes>64u*1024*1024)throw std::runtime_error("MAX immutable texture packet exceeds limit");pending_.textures.resize((offset+bytes)/4);std::memcpy(reinterpret_cast<std::uint8_t*>(pending_.textures.data())+offset,source,bytes);resources_.push_back({address,bytes,offset});
 for(const auto& [base,t]:targets_)if(t.gpuOwned&&std::uint64_t(address)<std::uint64_t(base)+t.stride*t.height*(t.format==3?4:2)&&std::uint64_t(address)+bytes>base)pending_.texturePatches.push_back({base,address,offset,bytes});
 return offset;
}
void GraphicsBridge::draw(int prim,const psp_vertex *v,int count,const psp_draw_state& s){
 if(count<=0)return;if(!v||count>65536)throw std::runtime_error("Invalid MAX GPU vertex count");
 // A target sampled after previous writes must observe those writes. Separate
 // immutable packets make this dependency explicit before any GPU execution.
 if(s.tex_enable&&!pending_.commands.empty()&&s.tex_bw>0&&s.tex_h>0){unsigned bits=s.tex_fmt==4?4:s.tex_fmt==5?8:(s.tex_fmt==3||s.tex_fmt==7)?32:16;auto& t=targets_.at(pending_.target);std::uint64_t bytes=std::uint64_t(s.tex_bw)*s.tex_h*bits/8,address=s.tex_addr&PSP_ADDR_MASK,end=std::uint64_t(pending_.target)+t.stride*t.height*(t.format==3?4:2);if(address<end&&address+bytes>pending_.target)flush();}
 if(pending_.commands.size()+unsigned(count)*3+8>4096||pending_.textures.size()>4u*1024*1024)flush();auto& t=target();
 if(pending_.commands.empty()){pending_.target=target_;pending_.stride=t.stride;pending_.width=t.width;pending_.height=t.height;pending_.format=t.format;if(!t.gpuOwned){const unsigned bytes=t.stride*t.height*(t.format==3?4:2);pending_.initialEncoded.resize(bytes/4);std::memcpy(pending_.initialEncoded.data(),psp_mem_ptr(target_,bytes),bytes);}}
 const unsigned texture=snapshotTexture(s);
 const bool wide=nativeWide_&&nativeWide_();
 const bool battle=wide&&target_==gameTarget&&alpha_max_scene_stage(psp_read32(0x08AD8FECu),
     psp_read16(0x08E75910u),psp_read16(0x08E75912u),psp_read16(0x08E75914u));
 auto add=[&](unsigned kind,const psp_vertex& a,const psp_vertex& b,const psp_vertex *c=nullptr){psp_vertex verts[]{a,b,c?*c:psp_vertex{}};auto state=s;nativeCanvas(std::span(verts,c?3u:2u),state,target_,wide);auto cmd=command(kind,verts,c?3:2,state,t.format,t.width,t.height);cmd[4]=texture;pending_.commands.push_back(cmd);const size_t start=pending_.palettes.size();pending_.palettes.resize(start+256);if(s.clut)std::memcpy(pending_.palettes.data()+start,s.clut,1024);++primitives_;};
 if(!battle)nativeMargins(std::span(v,unsigned(count)),prim,s,target_,wide,[&](int,std::span<const psp_vertex> q){add(0,q[0],q[1],q.data()+2);add(0,q[1],q[2],q.data()+3);});
 if(prim==PSP_PRIM_TRIANGLES){for(int i=0;i+2<count;i+=3)add(0,v[i],v[i+1],v+i+2);}
 else if(prim==PSP_PRIM_TRIANGLE_STRIP){for(int i=0;i+2<count;++i)add(0,v[i],v[i+1],v+i+2);}
 else if(prim==PSP_PRIM_TRIANGLE_FAN){for(int i=1;i+1<count;++i)add(0,v[0],v[i],v+i+1);}
 else if(prim==PSP_PRIM_SPRITES){for(int i=0;i+1<count;i+=2)add(1,v[i],v[i+1]);}
 else throw std::runtime_error("MAX GPU primitive has not been verified");
}
}
