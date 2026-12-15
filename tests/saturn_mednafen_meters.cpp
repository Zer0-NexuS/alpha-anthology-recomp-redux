// Original descriptor execution and actual GPU capture boundary. No game-state
// resume and no claim of Windows GPU pixel execution.
#include "gpu_capture.h"
#include "gpu_frame.h"
extern "C" {
#include "viewport.h"
#include "mednafen_cpu.h"
#include "hud_layout.h"
}
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <vector>
static unsigned checks,parts[2];
static void check(bool ok,const char* why){++checks;if(!ok)throw std::runtime_error(why);}
static unsigned word(const uint8_t*p,unsigned a){return unsigned(p[a])*256+p[a+1];}
static void put16(saturn*s,unsigned a,int v){auto*p=s->wram_h+(a-0x06000000u);p[0]=unsigned(v)>>8;p[1]=v;}
static void put32(saturn*s,unsigned a,unsigned v){put16(s,a,v>>16);put16(s,a+2,v);}
static void call(saturn*s,unsigned pc,unsigned r4,unsigned r5=0,unsigned r6=0,unsigned r7=0){
 sh2_reset(&s->master,s,0,pc,0x06007f00);auto*c=&s->master;c->pr=0x06007f80;c->r[4]=r4;c->r[5]=r5;c->r[6]=r6;c->r[7]=r7;
 unsigned n=0;while(c->pc!=0x06007f80)check(++n<100000&&sh2_step(c)>0,"original descriptor code did not return");
}
struct Captured{
 std::vector<saturn_vk_vdp1_op> source,native;
 static int dispatch(void*u,void*p){auto&t=*static_cast<Captured*>(u);auto&f=*static_cast<alpha::saturn::GpuFrame*>(p);for(auto&b:f.batches){t.source.insert(t.source.end(),b.source.begin(),b.source.end());t.native.insert(t.native.end(),b.native.begin(),b.native.end());}return !f.readback;}
};

static unsigned check_yellow_fills(const saturn& fixture){
 unsigned scenarios=0;
 for(unsigned width:{384u,512u})for(unsigned life:{0u,27u,125u}){
  auto machine=std::make_unique<saturn>(fixture);
  auto* s=machine.get();
  s->cur=nullptr;s->pending_ckchg=s->scu_ipend=0;
  s->vdp2_reg[0]=0x8001;
  s->vdp1_fb_override=s->vdp1_mesh_override=nullptr;
  put16(s,0x060793b0,-16);put16(s,0x060793b2,-12);
  put16(s,0x060694fc,0);put32(s,0x0600701c,0x0607bc20);
  for(unsigned slot:{5u,7u}){
   const unsigned descriptor=0x0607bc28u+slot*24u;
   const unsigned edge=slot==5?175u-life:208u+life;
   put16(s,descriptor+8,edge);put16(s,descriptor+16,edge);
  }
  check(alpha_saturn_viewport_width(s,width)&&alpha_saturn_viewport_features(s,4),"configure life tags");
  call(s,0x060169e6,0x06007000);
  const unsigned count=word(s->wram_h,0x694fc);
  check(count>0&&count<64,"retail health packet count");
  std::memcpy(s->vdp1_vram,s->wram_h+0x69500,count*32u);
  s->vdp1_vram[count*32u]=0x80;
  for(bool enabled:{false,true,false}){
   check(alpha_saturn_viewport_set_max_meter(s,enabled),"toggle enhanced yellow fill");
   Captured capture;
   auto* c=alpha_saturn_canvas_create(s);
   check(c&&alpha_saturn_canvas_viewport(c,width)&&alpha_saturn_canvas_gpu_configure(c,&capture,Captured::dispatch),
         "create health GPU capture");
   alpha_saturn_canvas_bind(c);vdp1_execute(s);
   check(alpha_saturn_canvas_gpu_flush(c,1),"capture original health list");
   alpha_saturn_canvas_unbind(c);alpha_saturn_canvas_destroy(c);
   check(capture.source.size()==count&&capture.native.size()==count,"retain all original health packets");
   unsigned yellow=0,damage=0,gradients=0;
   for(unsigned n=0;n<count;++n){
    const auto& source=capture.source[n];
    const auto& native=capture.native[n];
    const bool shaded=(native.flip&ALPHA_HUD_MAX_YELLOW_FILL)!=0;
    check(!(source.flip&ALPHA_HUD_MAX_YELLOW_FILL)&&source.flat==native.flat,
          "MAX fill preserves guest ink");
    if(source.flat==0x1b3||source.flat==0x1c3)++damage;
    if(source.flat!=0x1d2){
     check(!shaded,"MAX fill must affect only yellow ink");
     continue;
    }
    ++yellow;gradients+=shaded;
    if(shaded)check(native.grda==(native.xy[0]>=width/2),"MAX ramp orientation follows the original player");
    if(width==384)for(unsigned x=0;x<8;x+=2)
     check(native.xy[x]==source.xy[x]+16,"4:3 enhanced HUD keeps retail fill geometry");
   }
   check(damage==2&&yellow==2&&gradients==(enabled&&life?2u:0u),"both yellow fills shade at the selected setting");
   check(!std::memcmp(s->vdp1_vram,s->wram_h+0x69500,count*32u),"MAX fill preserves original health commands");
   ++scenarios;
  }
  alpha_mednafen_detach(s);alpha_saturn_viewport_detach(s);
 }
 return scenarios;
}

int main(int argc,char**argv){try{
 if(argc!=2)return 2;auto fixture=std::make_unique<saturn>();std::ifstream input(argv[1],std::ios::binary);input.read(reinterpret_cast<char*>(fixture.get()),sizeof(*fixture));if(!input)return 2;
 unsigned scenarios=0,linkChecks=0;
 for(int style=-2;style<=1;++style)for(unsigned hardware:{320u,352u}){
  auto machine=std::make_unique<saturn>(*fixture);auto*s=machine.get();s->cur=nullptr;s->pending_ckchg=s->scu_ipend=0;s->vdp2_reg[0]=0x8000u|(hardware==352);s->vdp1_fb_override=s->vdp1_mesh_override=nullptr;
  put16(s,0x060793b0,-(384-int(hardware))/2);put16(s,0x060793b2,-20);put16(s,0x060694fc,0);put32(s,0x0600701c,0x0607c4b4);
  if(style>=-1)for(unsigned side=0;side<2;++side){s->wram_h[0x7030]=uint8_t(style);call(s,0x0603b29e,0x06007000,side?0x0607c6e4:0x0607c60c,144,side);}
  check(alpha_saturn_viewport_width(s,512)&&alpha_saturn_viewport_features(s,4),"configure meter tags");call(s,0x060169e6,0x06007000);
  alpha_saturn_viewport_status status{};alpha_saturn_viewport_status_get(s,&status);check(!status.fault,"original descriptor identity rejected");
  const unsigned count=word(s->wram_h,0x694fc);check(count>0&&count<128,"original packet count");
  std::vector<uint8_t> original(s->wram_h+0x69500,s->wram_h+0x69500+count*32);
  for(unsigned i=0;i<count;++i){auto packet=std::array<uint8_t,32>{};std::copy_n(original.data()+i*32,32,packet.data());unsigned role=alpha_saturn_viewport_hud_role(s,packet.data());check(role==10||role==11,"meter piece lost producer identity");
   for(unsigned link=0;link<4;++link){packet[0]=(packet[0]&0xcfu)|(link<<4);packet[2]=0x19;packet[3]=0x28;check(alpha_saturn_viewport_hud_role(s,packet.data())==role,"retail list linking detached a meter piece");++linkChecks;}
   packet[0]^=0x40;check(!alpha_saturn_viewport_hud_role(s,packet.data()),"skip/end control must remain part of packet identity");
  }
  std::memcpy(s->vdp1_vram,original.data(),original.size());auto*last=s->vdp1_vram+(count-1)*32;last[0]=(last[0]&0xcfu)|0x10u;last[2]=(count*4)>>8;last[3]=count*4;s->vdp1_vram[count*32]=0x80;
  // Identical original packets survive both format changes. Validate every
  // emitted component, including the retail finalizer's ASSIGN packet.
  for(const auto [width,maxMeter]:std::array{std::pair{512u,false},std::pair{384u,false},
      std::pair{512u,true},std::pair{384u,true},std::pair{512u,false}}){
   check(alpha_saturn_viewport_width(s,width)&&alpha_saturn_viewport_features(s,4),"switch format without discarding producer identity");
   check(alpha_saturn_viewport_set_max_meter(s,maxMeter),"switch meter layout without discarding producer identity");
   Captured captured;auto*c=alpha_saturn_canvas_create(s);check(c&&alpha_saturn_canvas_viewport(c,width)&&alpha_saturn_canvas_gpu_configure(c,&captured,Captured::dispatch),"create actual GPU capture path");alpha_saturn_canvas_bind(c);vdp1_execute(s);check(alpha_saturn_canvas_gpu_flush(c,1),"capture original meter list");alpha_saturn_canvas_unbind(c);alpha_saturn_canvas_destroy(c);
   check(captured.source.size()==count&&captured.native.size()==count,"all meter pieces reach GPU boundary");int lo[2]{99999,99999},hi[2]{-99999,-99999};unsigned sides[2]{};
   for(unsigned n=0;n<count;++n){const auto&a=captured.source[n];const auto&b=captured.native[n];unsigned role=(b.flip>>20)&15u;check(role==10||role==11,"GPU boundary lost a linked cap");unsigned side=role-10;++sides[side];++parts[side];int offset=(int(width)-384)/2+(maxMeter?0:8),delta=(int(width)-int(hardware))/2+(side?offset:-offset);
    for(unsigned j=0;j<8;j+=2){check(b.xy[j]==a.xy[j]+delta&&b.xy[j+1]==a.xy[j+1],"whole meter geometry must move together at the requested width");lo[side]=std::min(lo[side],b.xy[j]);hi[side]=std::max(hi[side],b.xy[j]);}
    check(a.tw==b.tw&&a.th==b.th&&a.chr==b.chr&&a.colr==b.colr&&a.pmod==b.pmod,"texture dimensions, aspect and colors unchanged");
   }
   const int inset=maxMeter?8:0;
   check(sides[0]&&sides[1]&&lo[0]==inset&&hi[1]==int(width)-1-inset,"both meter assemblies must match the selected inset");++scenarios;

  }
  check(!std::memcmp(s->wram_h+0x69500,original.data(),original.size()),"native placement must preserve original game packets");alpha_mednafen_detach(s);alpha_saturn_viewport_detach(s);
 }
 const unsigned yellowScenarios=check_yellow_fills(*fixture);
 std::printf("{\"passed\":true,\"checks\":%u,\"style_branches\":[-1,0,1],\"hardware_widths\":[320,352],\"format_sequence\":[512,384,512,384,512],\"meter_layouts\":[\"saturn\",\"max\"],\"scenarios\":%u,\"yellow_fill_scenarios\":%u,\"link_identity_checks\":%u,\"parts\":[%u,%u],\"both_insets_checked\":true,\"source_packets_preserved\":true,\"windows_gpu_execution\":false}\n",checks,scenarios,yellowScenarios,linkChecks,parts[0],parts[1]);return 0;
 }catch(const std::exception&e){std::fprintf(stderr,"Meter regression: %s\n",e.what());return 1;}}
