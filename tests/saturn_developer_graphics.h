#pragma once
// Test-only graphics reference. Keeps actual ordered GPU command history;
// neither this rasterizer nor these snapshots enter the Windows player.
extern "C" {
#include "canvas.h"
#include "hud_layout.h"
}
struct DeveloperGraphics {
 std::unique_ptr<saturn> native=std::make_unique<saturn>(),source=std::make_unique<saturn>();
 static void raster(saturn *s,const saturn_vk_vdp1_op& op){
  auto *colour=s->vdp1_fb[op.target],*mesh=s->vdp1_meshfb[op.target];
  unsigned role=(op.flip>>20)&15u;
  if(role>=ALPHA_HUD_BACK_LEFT&&role<=ALPHA_HUD_FRAME){
   // Consume the actual runtime semantic packet. The private texture oracle
   // takes its original quad and inserts the same native strips as the GPU.
   auto original=op;
   if(role==ALPHA_HUD_FRAME||role==ALPHA_HUD_BACK_LEFT){original.xy[0]+=80;original.xy[6]+=80;}
   if(role==ALPHA_HUD_FRAME||role==ALPHA_HUD_BACK_RIGHT){original.xy[2]-=80;original.xy[4]-=80;}
   if(!alpha_saturn_canvas_hud_raster(s,colour,mesh,&original,role))throw std::runtime_error("Private live HUD packet changed");
  }else if(op.kind==SATURN_VK_VDP1_QUAD||op.kind==SATURN_VK_VDP1_LINE)alpha_saturn_canvas_raster(s,colour,mesh,&op);
  else if(op.kind==SATURN_VK_VDP1_ERASE){for(int y=std::max(0,op.xy[1]);y<=std::min(255,op.xy[3]);++y)for(int x=std::max(0,op.xy[0]);x<std::min(512,op.xy[2]);++x){unsigned at=(y*512+x)*2;colour[at]=op.flat>>8;colour[at+1]=op.flat;mesh[at]=mesh[at+1]=0;}}
  else if(op.kind==SATURN_VK_VDP1_FB_WRITE){for(unsigned n=0;n<op.tw;++n){unsigned at=(op.chr+n)&(VDP1_FB_SZ-1);colour[at]=op.flat>>(8*(op.tw-1-n));mesh[at&~1u]=mesh[(at&~1u)+1]=0;}}
  else throw std::runtime_error("Developer graphics primitive changed");
 }
 void accept(const alpha::saturn::GpuFrame& f){
  for(const auto& batch:f.batches){
   if(batch.kind==alpha::saturn::GpuBatch::Kind::RestoreNativeFromSource){
    const int ox=int32_t(batch.restoreGeometry[0]),oy=int32_t(batch.restoreGeometry[1]);const unsigned w=batch.restoreGeometry[2],h=batch.restoreGeometry[3];
    for(unsigned bank=0;bank<2;++bank)for(int y=0;y<256;++y)for(int x=0;x<512;++x){const int qx=x-ox,qy=y-oy;unsigned dst=(y*512+x)*2;bool valid=qx>=0&&qy>=0&&qx<int(w)&&qy<int(h);unsigned src=(valid?(qy*512+qx):0)*2;
     for(unsigned n=0;n<2;++n){native->vdp1_fb[bank][dst+n]=valid?source->vdp1_fb[bank][src+n]:0;native->vdp1_meshfb[bank][dst+n]=valid?source->vdp1_meshfb[bank][src+n]:0;}}
    continue;
   }
   for(const auto& patch:batch.material){if(patch.offset+patch.bytes.size()>VDP1_VRAM_SZ)throw std::runtime_error("Developer material overflow");std::memcpy(native->vdp1_vram+patch.offset,patch.bytes.data(),patch.bytes.size());std::memcpy(source->vdp1_vram+patch.offset,patch.bytes.data(),patch.bytes.size());}
   for(const auto& op:batch.source)raster(source.get(),op);
   for(const auto& op:batch.native)raster(native.get(),op);
  }
 }
 void save(const alpha::saturn::GpuFrame& f,const std::filesystem::path& path){
  std::ofstream out(path,std::ios::binary);out.write("ANATRF01",8);out.write(reinterpret_cast<const char*>(f.params.data()),sizeof(f.params));out.write(reinterpret_cast<const char*>(f.backgrounds.data()),f.backgrounds.size());out.write(reinterpret_cast<const char*>(f.palette.data()),f.palette.size());
  for(unsigned kind=0;kind<2;++kind)for(unsigned bank=0;bank<2;++bank)for(unsigned i=0;i<131072;++i){auto *p=kind?native->vdp1_meshfb[bank]:native->vdp1_fb[bank];uint32_t v=(unsigned(p[i*2])<<8)|p[i*2+1];out.write(reinterpret_cast<const char*>(&v),4);}if(!out)throw std::runtime_error("Cannot save developer graphics reference");
 }
};
