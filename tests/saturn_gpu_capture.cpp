// Validate ordering and hardware readback contracts without claiming GPU output.
#include "gpu_capture.h"
#include "gpu_frame.h"
#include "../src/anthology_timing.h"
#include <cassert>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <memory>
using alpha::saturn::GpuFrame;
using alpha::saturn::GpuBatch;
static saturn_vdp1_gpu_sink sink{};static unsigned role;
extern "C" void vdp1_gpu_bind(saturn *,const saturn_vdp1_gpu_sink *s){sink=s?*s:saturn_vdp1_gpu_sink{};}
extern "C" unsigned alpha_saturn_viewport_hud_role(const saturn *,const uint8_t *){return role;}
struct Check {
 unsigned calls=0,reads=0;GpuFrame last;std::vector<uint8_t> material=std::vector<uint8_t>(524288);
 static int dispatch(void *u,void *p){auto& c=*static_cast<Check*>(u);auto& f=*static_cast<GpuFrame*>(p);++c.calls;
  for(const auto& b:f.batches)for(const auto& patch:b.material)std::memcpy(c.material.data()+patch.offset,patch.bytes.data(),patch.bytes.size());
  if(f.readback){++c.reads;f.feedback.resize(262144);for(unsigned i=0;i<262144;++i)f.feedback[i]=(i*13+0x1234)&65535;}
  c.last=f;return 1;
 }
};
int main(){
 auto machine=std::unique_ptr<saturn,decltype(&std::free)>(static_cast<saturn*>(std::calloc(1,sizeof(saturn))),std::free);assert(machine);auto *s=machine.get();s->vdp2_reg[0]=0x8001;
 auto *canvas=alpha_saturn_canvas_create(s);assert(canvas);Check check;assert(alpha_saturn_canvas_viewport(canvas,512));assert(alpha_saturn_canvas_gpu_configure(canvas,&check,Check::dispatch));alpha_saturn_canvas_bind(canvas);
 saturn_vk_vdp1_op op{};op.kind=SATURN_VK_VDP1_QUAD;op.textured=1;op.tw=16;op.th=16;op.sys_x1=351;op.sys_y1=223;op.usr_x1=351;op.usr_y1=223;op.xy[0]=op.xy[6]=0;op.xy[2]=op.xy[4]=15;op.xy[5]=op.xy[7]=15;
 s->vdp1_vram[8192]=11;assert(sink.enqueue(sink.userdata,&op)==1);
 // A later texture write must not retroactively modify the preceding draw.
 s->vdp1_vram[8192]=99;alpha_saturn_gpu_material_write(s,0x05c02000,1);assert(sink.enqueue(sink.userdata,&op)==1);assert(alpha_saturn_canvas_gpu_flush(canvas,1));
 assert(check.last.batches.size()==3);auto& first=check.last.batches[1];auto& second=check.last.batches[2];assert(first.material.size()==1&&first.material[0].bytes.size()==524288&&first.material[0].bytes[8192]==11);assert(second.material.size()==1&&second.material[0].offset==8192&&second.material[0].bytes.size()==1024&&second.material[0].bytes[0]==99);
 assert(first.source[0].xy[0]==0&&first.native[0].xy[0]==80);assert(first.native[0].sys_x1==511&&first.native[0].usr_x1==511);assert(check.last.params[784]==80&&check.last.params[786]==352);assert(check.material[8192]==99);
 auto before=check.calls;assert(alpha_saturn_canvas_gpu_flush(canvas,0));assert(check.calls==before);
 // Original framebuffer addresses are preserved in the source stream. Only
 // the native presentation address gains its 80-pixel canvas origin.
 auto write=op;write.kind=SATURN_VK_VDP1_FB_WRITE;write.chr=6;write.tw=4;write.flat=0x1234abcd;assert(sink.enqueue(sink.userdata,&write)==1);assert(alpha_saturn_canvas_gpu_flush(canvas,0));auto& b=check.last.batches[0];assert(b.source.size()==1&&b.native.size()==4);for(unsigned n=0;n<4;++n){assert(b.native[n].chr==166+n);assert(b.native[n].tw==1);assert(b.native[n].flat==((0x1234abcdu>>(24-n*8))&255));}
 // A guest read requests authoritative source-GPU data, in big-endian order.
 alpha_saturn_gpu_framebuffer_read(s,0x05c80000,2);assert(check.reads==1);assert(s->vdp1_fb[0][0]==0x12&&s->vdp1_fb[0][1]==0x34);assert(s->vdp1_fb[1][2]==0x12&&s->vdp1_fb[1][3]==0x41);alpha_saturn_gpu_framebuffer_read(s,0x05c80000,2);assert(check.reads==1);
 assert(alpha_saturn_canvas_viewport(canvas,384));assert(alpha_saturn_canvas_gpu_flush(canvas,1));assert(check.last.params[784]==16);assert(check.last.batches[0].kind==GpuBatch::Kind::RestoreNativeFromSource);assert(!check.last.present);
 // Rebuilding the back bank must not expose the old source-bank HUD in the
 // new format. The next display swap can show the correctly formatted bank.
 s->fb_draw=0;op.target=0;assert(sink.enqueue(sink.userdata,&op)==1);assert(alpha_saturn_canvas_gpu_flush(canvas,1));assert(!check.last.present);
 s->fb_draw=1;assert(alpha_saturn_canvas_gpu_flush(canvas,1));assert(check.last.present&&check.last.width==384);
 s->vdp2_reg[0]=0x8000;sink.reset(sink.userdata);s->vdp2_reg[0]=0x8001;assert(alpha_saturn_canvas_gpu_flush(canvas,0));assert(check.last.batches[0].restoreGeometry[0]==32&&check.last.params[784]==16);
 // Exact rational deadlines neither accumulate truncated nanoseconds nor
 // alter native CPU cycle counts.
 for(uint64_t i=0;i<100000;++i){auto dt=alpha::gameTimeNs(i+1)-alpha::gameTimeNs(i);assert(dt==16767999||dt==16768000);}assert(alpha::gameTimeNs(59637405)==1000000000000000ULL);
 alpha_saturn_canvas_unbind(canvas);alpha_saturn_canvas_destroy(canvas);
 std::puts("{\"passed\":true,\"ordering\":true,\"texture_snapshots\":true,\"readback_endianness\":true,\"native_origins\":true,\"timing_intervals\":100000,\"gpu_execution_tested\":false}");
}
