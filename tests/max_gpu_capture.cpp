// Developer-only actual GE primitive inputs and independent raster outputs.
#include "../src/max/gpu_protocol.h"
extern "C" {
#include <psprecomp/mem.h>
#include <psprecomp/hle.h>
}
#include <filesystem>
#include <fstream>
#include <vector>
#include <set>
#include <cstdlib>
#include <cstring>
#include <memory>
namespace {
struct Record {unsigned frame,target,stride,fmt,width=480,height=272;std::vector<alpha::max::DrawCommand> commands;std::vector<uint8_t> texture,palette;std::vector<uint32_t> initial,depth;};
std::unique_ptr<Record> pending;std::set<uint64_t> seen;unsigned captured=0;
std::vector<uint32_t> targetPixels(const Record& r){std::vector<uint32_t> p(r.width*r.height);for(unsigned y=0;y<r.height;++y)for(unsigned x=0;x<r.width;++x){unsigned a=r.target+(y*r.stride+x)*(r.fmt==3?4:2);p[y*r.width+x]=r.fmt==3?psp_read32(a):psp_read16(a);}return p;}
}
extern "C" void alpha_max_gpu_capture_begin(int prim,const psp_vertex*v,int n,const psp_draw_state*s,uint32_t target,unsigned stride,int fmt){
 const char *dir=getenv("MAX_GPU_CAPTURE");if(!dir||pending)return;
 unsigned pixelFrame=0,pixelX=0,pixelY=0;
 const char *pixelSpec=getenv("MAX_GPU_CAPTURE_PIXEL");
 const bool pixelProbe=pixelSpec&&std::sscanf(pixelSpec,"%u,%u,%u",&pixelFrame,&pixelX,&pixelY)==3;
 if(captured>=(pixelProbe?1024u:48u))return;
 unsigned from=4000;if(const char *p=getenv("MAX_GPU_CAPTURE_FROM"))from=unsigned(strtoul(p,nullptr,0));const unsigned frame=unsigned(psp_display_vblanks());if(frame<from||!target||!stride||fmt<0||fmt>3||s->tex_fmt<0||s->tex_fmt>7)return;
 uint64_t key=uint64_t(prim)|uint64_t(s->tex_fmt)<<4|uint64_t(s->tex_func)<<8|uint64_t(s->blend)<<12|uint64_t(s->blend_op)<<13|uint64_t(s->blend_src)<<17|uint64_t(s->blend_dst)<<21|uint64_t(s->atest_func)<<25|uint64_t(fmt)<<29|uint64_t(s->gouraud)<<31|uint64_t(s->sc_x0&255)<<32;
 const bool wide=getenv("MAX_NATIVE_WIDE_REFERENCE")!=nullptr;
 if(pixelProbe){
  if(frame!=pixelFrame||target!=0x04088000u||n<2||pixelX>=512||pixelY>=224)return;
  int left=v[0].x,right=left,top=v[0].y,bottom=top;
  for(int i=1;i<n;++i){left=std::min(left,v[i].x);right=std::max(right,v[i].x);top=std::min(top,v[i].y);bottom=std::max(bottom,v[i].y);}
  if(int(pixelX)<std::max(left,s->sc_x0)||int(pixelX)>=std::min(right,s->sc_x1+1)||int(pixelY)<std::max(top,s->sc_y0)||int(pixelY)>=std::min(bottom,s->sc_y1+1))return;
 }
 if(wide){if(target!=0x04088000||n<2)return;int left=v[0].x,right=left;for(int i=1;i<n;++i){left=std::min(left,v[i].x);right=std::max(right,v[i].x);}key|=uint64_t(left==0&&right<=64)<<40;key|=uint64_t(left>=448&&right==512)<<41;key|=uint64_t(s->clear!=0)<<42;}
 if(!pixelProbe&&!seen.insert(key).second)return;
 auto r=std::make_unique<Record>();r->frame=frame;r->target=target;r->stride=stride;r->fmt=unsigned(fmt);
 if(wide){r->width=512;r->height=224;}const auto width=r->width,height=r->height;
 auto add=[&](unsigned kind,const psp_vertex *a,const psp_vertex*b,const psp_vertex*c=nullptr){psp_vertex points[]{*a,*b,c?*c:psp_vertex{}};auto cmd=alpha::max::command(kind,points,c?3:2,*s,unsigned(fmt),width,height);cmd[4]=0;r->commands.push_back(cmd);};
 if(prim==PSP_PRIM_TRIANGLES)for(int i=0;i+2<n;i+=3)add(0,v+i,v+i+1,v+i+2);
 else if(prim==PSP_PRIM_TRIANGLE_STRIP)for(int i=0;i+2<n;++i)add(0,v+i,v+i+1,v+i+2);
 else if(prim==PSP_PRIM_TRIANGLE_FAN)for(int i=1;i+1<n;++i)add(0,v,v+i,v+i+1);
 else if(prim==PSP_PRIM_SPRITES)for(int i=0;i+1<n;i+=2)add(1,v+i,v+i+1);
 if(r->commands.empty()||r->commands.size()>4096)return;
 unsigned bits=s->tex_fmt==4?4:s->tex_fmt==5?8:(s->tex_fmt==3||s->tex_fmt==7)?32:16;unsigned bytes=s->tex_enable?unsigned(s->tex_bw)*unsigned(s->tex_h)*bits/8:4;
 if(bytes>4*1024*1024)return;bytes=(bytes+3)&~3u;r->texture.resize(bytes);if(s->tex_enable&&psp_mem_read_block(r->texture.data(),s->tex_addr,bytes))return;
 r->palette.resize(1024);if(s->clut)std::memcpy(r->palette.data(),s->clut,1024);r->initial=targetPixels(*r);r->depth.resize(width*height);pending=std::move(r);
}
extern "C" void alpha_max_gpu_capture_end(void){
 if(!pending)return;auto r=std::move(pending);const auto expected=targetPixels(*r);const char *dir=getenv("MAX_GPU_CAPTURE");std::filesystem::create_directories(dir);auto path=std::filesystem::path(dir)/("draw-"+std::to_string(captured++)+".mgpu");std::ofstream out(path,std::ios::binary);out.write("AMXGPU02",8);uint32_t header[]{r->width,r->height,unsigned(r->commands.size()),unsigned(r->texture.size()),unsigned(r->palette.size()),r->frame,r->target,r->fmt};out.write(reinterpret_cast<char*>(header),sizeof(header));
 for(auto b:{std::pair<const void*,size_t>{r->commands.data(),r->commands.size()*sizeof(alpha::max::DrawCommand)},{r->texture.data(),r->texture.size()},{r->palette.data(),r->palette.size()},{r->initial.data(),r->initial.size()*4},{r->depth.data(),r->depth.size()*4},{expected.data(),expected.size()*4}})out.write(static_cast<const char*>(b.first),b.second);
 if(!out)throw std::runtime_error("Cannot save actual MAX primitive reference");
}
