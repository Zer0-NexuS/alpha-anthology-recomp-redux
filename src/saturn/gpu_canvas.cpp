// Ordered GPU input capture. This file never decodes a texture or draws pixels.
#include "gpu_capture.h"
extern "C" {
#include "stage_decor_layout.h"
}
#include "gpu_frame.h"
extern "C" {
#include "viewport.h"
#include "hud_layout.h"
#include "loading.h"
#include "scene_layout.h"
#include "story_layout.h"
#include "select_layout.h"
#include "versus_layout.h"
#include "round_layout.h"
#include "transition_layout.h"
#include "outcome_layout.h"
#include "battle_layout.h"
#include "background_travel.h"
}
#include <algorithm>
#include <array>
#include <cstring>
#include <exception>
#include <new>
#include <stdexcept>
#include <string>
#include <cstdio>
#include <limits>
using alpha::saturn::GpuFrame;
using alpha::saturn::GpuBatch;
struct alpha_saturn_canvas {
 saturn *machine;unsigned width=512;void *userdata=nullptr;alpha_saturn_gpu_dispatch dispatch=nullptr;
 GpuFrame pending;std::array<bool,512> dirty{};bool sourceDirty=false;std::string error;
 bool presented=false,changingFormat=false,formattedBanks[2]{true,true};
 bool selectionResolved=false,versusScene=false,roundScene=false;std::array<std::array<bool,2>,2> selectionBanners{};
 unsigned selectionTitlePeriod=0;
 struct Portrait {int lo=std::numeric_limits<int>::max(),hi=std::numeric_limits<int>::min();std::vector<std::pair<unsigned,unsigned>> commands;};
 std::array<Portrait,2> selectionPortraits;
 Portrait quoteTicker;
 std::vector<std::pair<unsigned,unsigned>> quoteContainers;
 struct Ribbon {unsigned batch,base,count;int grid,phase,lo,hi;bool valid=true;saturn_vk_vdp1_op cell;unsigned insert=0;uint64_t occupied=0;};
 std::vector<Ribbon> roundRibbons;
 struct Mask {unsigned batch,target;int lo=99999,hi=-99999,top=99999,bottom=-99999;std::vector<unsigned> commands;};
 std::vector<Mask> transitionMasks;
 unsigned outcomeScene=0;
 explicit alpha_saturn_canvas(saturn *s):machine(s){dirty.fill(true);}
};
namespace {
alpha_saturn_canvas *bound=nullptr;
void finishLayouts(alpha_saturn_canvas *c){
 for(const auto& mask:c->transitionMasks){
  // The separate Alpha/Zero logo is only 128 pixels high. Only the full
  // 384x256 decorative mask has this complete source-canvas footprint.
  if(mask.lo!=64||mask.hi!=447||mask.top>0||mask.bottom<223)continue;
  for(unsigned index:mask.commands){auto& op=c->pending.batches[mask.batch].native[index];alpha_transition_scale(&op);op.sys_x1=int(c->width)-1;}
 }
 c->transitionMasks.clear();
 for(unsigned side=0;side<2;++side){auto& group=c->selectionPortraits[side];if(group.commands.empty())continue;
  const int delta=side?int(c->width)-1-group.hi:-group.lo;
  for(auto [batch,index]:group.commands){auto& op=c->pending.batches[batch].native[index];for(unsigned n=0;n<8;n+=2)op.xy[n]+=delta;}
  group.commands.clear();group.lo=std::numeric_limits<int>::max();group.hi=std::numeric_limits<int>::min();
 }
 // Quote tickers have one or two columns depending on the localized text.
 // Move their complete emitted group, then finish the caption against that
 // actual inner edge so its extra cells cannot cover the second column.
 unsigned quoteWidth=16;
 auto& ticker=c->quoteTicker;
 if(!ticker.commands.empty()){
  quoteWidth=unsigned(ticker.hi-ticker.lo+1);
  const int delta=int(c->width)-1-ticker.hi;
  for(auto [batch,index]:ticker.commands){auto& op=c->pending.batches[batch].native[index];for(unsigned n=0;n<8;n+=2)op.xy[n]+=delta;}
  ticker=alpha_saturn_canvas::Portrait{};
 }
 for(auto [batch,index]:c->quoteContainers){
  auto& commands=c->pending.batches[batch].native;saturn_vk_vdp1_op extension[6];
  unsigned count=alpha_quote_container_extensions(c->machine,&commands[index],extension,quoteWidth);
  commands.insert(commands.end(),extension,extension+count);
 }
 c->quoteContainers.clear();
 // Finish each KNOCK OUT row at its own depth. The source can wrap
 // either end or omit individual cells. A span alone cannot detect holes.
 // Insert in reverse order so earlier batch offsets remain valid.
 for(auto it=c->roundRibbons.rbegin();it!=c->roundRibbons.rend();++it){
  const auto& row=*it;
  const bool knockout=row.count==6;
  if(!row.valid||row.hi-row.lo+1<(knockout?192:384))continue;
  auto& commands=c->pending.batches[row.batch].native;
  std::array<saturn_vk_vdp1_op,33> missing;
  unsigned size=0;
  for(int x=row.grid?row.grid-16:0;x<int(c->width);x+=16){
   const int column=(x-row.grid)/16;
   if(knockout?(row.occupied&(UINT64_C(1)<<(column+1))):(x>=row.lo&&x<=row.hi))continue;
   auto cell=row.cell;int index=((row.phase+column)%int(row.count)+int(row.count))%int(row.count);
   cell.chr=row.base+unsigned(index)*128u;cell.flip|=12u<<20;
   int delta=x-cell.xy[0];for(unsigned n=0;n<8;n+=2)cell.xy[n]+=delta;
   missing[size++]=cell;
  }
  commands.insert(knockout?commands.begin()+row.insert:commands.end(),missing.begin(),missing.begin()+size);
 }
 c->roundRibbons.clear();
}
void geometry(alpha_saturn_canvas *c,int& sw,int& sh,int& x,int& y){vdp2_display_size(c->machine,&sw,&sh);if(sw<1||sw>512||sh<1||sh>256)throw std::runtime_error("Unsupported GPU source geometry");x=(int(c->width)-sw)/2;y=(224-sh)/2;}
void clip(int32_t& lo,int32_t& hi,int origin,int source,int target){if(lo<=0&&hi>=source-1){lo=0;hi=target-1;}else{lo+=origin;hi+=origin;}}
saturn_vk_vdp1_op transform(alpha_saturn_canvas *c,const saturn_vk_vdp1_op& input){
 auto op=input;int sw,sh,x,y;geometry(c,sw,sh,x,y);
 if(op.kind==SATURN_VK_VDP1_ERASE){
  if(op.xy[0]<=0&&op.xy[2]>=sw){op.xy[0]=0;op.xy[2]=int(c->width);}else{op.xy[0]+=x;op.xy[2]+=x;}
  if(op.xy[1]<=0&&op.xy[3]>=sh-1){op.xy[1]=0;op.xy[3]=223;}else{op.xy[1]+=y;op.xy[3]+=y;}return op;
 }
 for(unsigned n=0;n<8;n+=2){op.xy[n]+=x;op.xy[n+1]+=y;}
 op.sys_x1=input.sys_x1>=sw-1&&!alpha_saturn_map_foreground(c->machine,c->width)?int(c->width)-1:input.sys_x1+x;op.sys_y1=input.sys_y1>=sh-1?223:input.sys_y1+y;
 clip(op.usr_x0,op.usr_x1,x,sw,c->width);clip(op.usr_y0,op.usr_y1,y,sh,224);
 if(alpha_transition_flat(&op)&&alpha_transition_scene(c->machine,c->width)){alpha_transition_scale(&op);op.sys_x1=int(c->width)-1;return op;}
 if(op.kind==SATURN_VK_VDP1_QUAD&&!op.textured&&!(op.pmod&4u)){
  int lo=input.xy[0],hi=lo;for(unsigned n=2;n<8;n+=2){lo=std::min(lo,input.xy[n]);hi=std::max(hi,input.xy[n]);}
  bool rect=input.xy[1]==input.xy[3]&&input.xy[5]==input.xy[7]&&input.xy[0]==input.xy[6]&&input.xy[2]==input.xy[4];
  for(unsigned n=0;n<8;n+=2)rect&=input.xy[n]==lo||input.xy[n]==hi;
  if(rect&&lo<=0&&hi>=sw-1)for(unsigned n=0;n<8;n+=2)op.xy[n]=input.xy[n]==lo?0:int(c->width)-1;
 }
 return op;
}
GpuBatch& drawBatch(alpha_saturn_canvas *c){
 bool changed=std::any_of(c->dirty.begin(),c->dirty.end(),[](bool b){return b;});
 if(c->pending.batches.empty()||c->pending.batches.back().kind!=GpuBatch::Kind::Draw||changed){c->pending.batches.emplace_back();c->selectionResolved=false;c->selectionBanners={};}
 auto& batch=c->pending.batches.back();
 if(changed){for(unsigned i=0;i<512;){if(!c->dirty[i]){++i;continue;}unsigned first=i;while(i<512&&c->dirty[i])c->dirty[i++]=false;unsigned offset=first*1024,bytes=(i-first)*1024;batch.material.push_back({offset,{c->machine->vdp1_vram+offset,c->machine->vdp1_vram+offset+bytes}});}}
 return batch;
}
unsigned meterCramWord(const saturn *s,unsigned pen){
 const unsigned offset=((s->vdp2_reg[0xe6/2]>>4)&7u)*256u;
 const unsigned mask=(s->vdp2_reg[0x0e/2]&0x1000u)?2047u:1023u;
 const unsigned at=((offset+pen)&mask)*2u;
 return (unsigned(s->cram[at])<<8)|s->cram[at+1];
}
void markShadedMeter(const saturn *s,unsigned role,saturn_vk_vdp1_op& op){
 // The original fill pens and direct RGB both use sprite priority and
 // colour-ratio slot zero in this battle screen's sprite mode.
 if((s->vdp2_reg[0xe0/2]&0x3fu)!=0x25u||(s->vdp2_reg[0x0e/2]&0x2000u))return;
 if(alpha_hud_yellow_fill_material(&op,role)){
  op.flip|=ALPHA_HUD_MAX_YELLOW_FILL;
  op.grda=role==ALPHA_HUD_LIFE_RIGHT;
  return;
 }
 if(!alpha_hud_power_fill_material(&op,role))return;
 op.flip|=ALPHA_HUD_SHADED_FILL;
 op.grda=op.textured?meterCramWord(s,op.colr+12u)|(meterCramWord(s,op.colr+13u)<<16):
                    meterCramWord(s,op.flat);
}
int enqueue(void *data,const saturn_vk_vdp1_op *input)noexcept{
 auto *c=static_cast<alpha_saturn_canvas*>(data);
 try{
  const auto& op=*input;if(op.target>1||op.kind<1||op.kind>4)throw std::runtime_error("Unsupported GPU primitive");
  auto& batch=drawBatch(c);if(batch.source.size()>=16384)throw std::runtime_error("GPU draw command limit exceeded");batch.source.push_back(op);c->sourceDirty=true;
  if(op.kind==SATURN_VK_VDP1_FB_WRITE){
   if(op.tw!=1&&op.tw!=2&&op.tw!=4)throw std::runtime_error("Invalid framebuffer store size");int sw,sh,x,y;geometry(c,sw,sh,x,y);
   for(unsigned n=0;n<op.tw;++n){unsigned at=(op.chr+n)&(VDP1_FB_SZ-1);int dx=int((at/2)%512)+x,dy=int(at/1024)+y;if(dx<0||dx>=int(c->width)||dy<0||dy>=224)continue;auto part=op;part.tw=1;part.chr=(dy*512+dx)*2+(at&1);part.flat=(op.flat>>(8*(op.tw-1-n)))&255;batch.native.push_back(part);}
  }else{
   if(!c->selectionResolved){c->selectionTitlePeriod=alpha_selection_title_period(c->machine,c->width);c->versusScene=alpha_versus_scene(c->machine,c->width);c->roundScene=alpha_round_scene(c->machine,c->width);c->outcomeScene=alpha_outcome_scene(c->machine,c->width);c->selectionResolved=true;}
   auto adjusted=transform(c,op);unsigned role=0;
   if(op.kind==SATURN_VK_VDP1_QUAD){unsigned packet=c->machine->vdp1_copr&(VDP1_VRAM_SZ-1);if(packet<=VDP1_VRAM_SZ-32)role=alpha_saturn_viewport_hud_role(c->machine,c->machine->vdp1_vram+packet);}
   const bool maxMeter=alpha_saturn_viewport_max_meter(c->machine);
   int treatment=alpha_hud_geometry_at_layout(role,&adjusted,c->width,maxMeter);if(treatment<0)throw std::runtime_error("Unsupported native HUD geometry");
   if(treatment==2){
    if(!op.textured||(op.pmod&4u)||((op.flip>>8)&15u)||op.xy[1]!=op.xy[3]||op.xy[5]!=op.xy[7]||op.xy[0]!=op.xy[6]||op.xy[2]!=op.xy[4]||op.xy[2]-op.xy[0]!=int(op.tw)-1||op.xy[5]-op.xy[1]!=int(op.th)-1)throw std::runtime_error("GPU HUD source geometry changed");
    if(role==ALPHA_HUD_FRAME){if(op.tw!=288||op.th!=24||(op.flip&3))throw std::runtime_error("GPU HUD frame changed");adjusted.xy[0]-=80;adjusted.xy[6]-=80;adjusted.xy[2]+=80;adjusted.xy[4]+=80;}
    else {if(op.tw!=192||op.th!=22)throw std::runtime_error("GPU HUD backing changed");if(role==ALPHA_HUD_BACK_LEFT){adjusted.xy[0]-=80;adjusted.xy[6]-=80;}else{adjusted.xy[2]+=80;adjusted.xy[4]+=80;}}
    adjusted.flip|=role<<20;
   }
   if(role==ALPHA_HUD_SUPER_LEFT||role==ALPHA_HUD_SUPER_RIGHT)adjusted.flip|=role<<20;
   if(maxMeter)markShadedMeter(c->machine,role,adjusted);
   if(c->selectionTitlePeriod){
    unsigned portrait=alpha_select_portrait_role(&adjusted);
    if(portrait){auto& group=c->selectionPortraits[portrait-14u];for(unsigned n=0;n<8;n+=2){group.lo=std::min(group.lo,adjusted.xy[n]);group.hi=std::max(group.hi,adjusted.xy[n]);}group.commands.emplace_back(unsigned(c->pending.batches.size()-1),unsigned(batch.native.size()));}
    else alpha_select_preview_geometry(&adjusted);
    alpha_select_mode_geometry(&adjusted);
   }
   if(c->versusScene)alpha_versus_geometry(&adjusted);
   const bool map=alpha_saturn_map_foreground(c->machine,c->width);
   const bool profile=alpha_saturn_profile_foreground(c->machine,c->width);
   if(map||profile)alpha_saturn_route_geometry(&adjusted,map,profile);
   if(c->outcomeScene)alpha_outcome_backing(&adjusted);
   if(c->outcomeScene==ALPHA_OUTCOME_QUOTE)alpha_quote_decoration(&adjusted);
   if(c->outcomeScene==ALPHA_OUTCOME_QUOTE&&alpha_quote_right_ticker(&adjusted)){
    auto& group=c->quoteTicker;for(unsigned n=0;n<8;n+=2){group.lo=std::min(group.lo,adjusted.xy[n]);group.hi=std::max(group.hi,adjusted.xy[n]);}
    group.commands.emplace_back(unsigned(c->pending.batches.size()-1),unsigned(batch.native.size()));
   }
   if(alpha_transition_cell(&adjusted)&&alpha_transition_scene(c->machine,c->width)){
    unsigned at=unsigned(c->pending.batches.size()-1);
    auto mask=std::find_if(c->transitionMasks.begin(),c->transitionMasks.end(),[&](const auto& m){return m.batch==at&&m.target==adjusted.target;});
    if(mask==c->transitionMasks.end()){c->transitionMasks.push_back({at,adjusted.target});mask=c->transitionMasks.end()-1;}
    mask->lo=std::min(mask->lo,adjusted.xy[0]);mask->hi=std::max(mask->hi,adjusted.xy[2]);mask->top=std::min(mask->top,adjusted.xy[1]);mask->bottom=std::max(mask->bottom,adjusted.xy[5]);mask->commands.push_back(unsigned(batch.native.size()));
   }
   batch.native.push_back(adjusted);
   saturn_vk_vdp1_op caveLeft[64];unsigned caveLeftCount=alpha_saturn_cave_left_extensions(c->machine,c->width,&adjusted,caveLeft);
   batch.native.insert(batch.native.end(),caveLeft,caveLeft+caveLeftCount);
   if(map){saturn_vk_vdp1_op extensions[4];const unsigned count=alpha_saturn_map_line_extensions(&adjusted,extensions);batch.native.insert(batch.native.end(),extensions,extensions+count);}
   if(c->roundScene){saturn_vk_vdp1_op extensions[4];unsigned count=alpha_round_backing_extensions(c->machine,&batch.native.back(),extensions);batch.native.insert(batch.native.end(),extensions,extensions+count);}
   if(c->outcomeScene==ALPHA_OUTCOME_QUOTE)c->quoteContainers.emplace_back(unsigned(c->pending.batches.size()-1),unsigned(batch.native.size()-1));
   if(c->roundScene){unsigned base=0,count=alpha_round_ribbon(&adjusted,&base);if(count){
    unsigned at=unsigned(c->pending.batches.size()-1);int grid=(adjusted.xy[0]%16+16)%16;
    int phase=(int((adjusted.chr-base)/128u)-(adjusted.xy[0]-grid)/16)%int(count);phase=(phase+int(count))%int(count);
    auto row=std::find_if(c->roundRibbons.begin(),c->roundRibbons.end(),[&](const auto& r){return r.batch==at&&r.base==base&&r.cell.target==adjusted.target&&r.cell.colr==adjusted.colr&&r.cell.xy[1]==adjusted.xy[1];});
    if(row==c->roundRibbons.end()){
     c->roundRibbons.push_back({at,base,count,grid,phase,adjusted.xy[0],adjusted.xy[2],true,adjusted,unsigned(batch.native.size())});
     row=c->roundRibbons.end()-1;
    }else{
     row->valid&=row->grid==grid&&row->phase==phase;
     row->lo=std::min(row->lo,adjusted.xy[0]);row->hi=std::max(row->hi,adjusted.xy[2]);
    }
    const int bit=1+(adjusted.xy[0]-grid)/16;
    if(bit>=0&&bit<=32)row->occupied|=UINT64_C(1)<<bit;
   }}
   if(c->versusScene){saturn_vk_vdp1_op bars[4];unsigned count=alpha_versus_bar_extensions(&adjusted,bars);batch.native.insert(batch.native.end(),bars,bars+count);}
   if(c->selectionTitlePeriod&&adjusted.chr>=0x2c880u&&adjusted.chr<=0x2e080u){
    unsigned row=adjusted.chr>=0x2d700u;
    if(!c->selectionBanners[adjusted.target][row]){
     saturn_vk_vdp1_op banner[16];unsigned count=alpha_select_banner_extensions(&adjusted,c->selectionTitlePeriod,banner);
     if(count){batch.native.insert(batch.native.end(),banner,banner+count);c->selectionBanners[adjusted.target][row]=true;}
    }
   }
   saturn_vk_vdp1_op storyExtensions[8];
   unsigned storyCount=alpha_story_container_extensions(c->machine,c->width,&adjusted,storyExtensions);
   batch.native.insert(batch.native.end(),storyExtensions,storyExtensions+storyCount);
   if(op.kind==SATURN_VK_VDP1_QUAD||op.kind==SATURN_VK_VDP1_LINE)c->formattedBanks[op.target]=true;
  }
  // Bound queued data, including fields hidden by the original load screen.
  if(c->pending.batches.size()>128)if(!alpha_saturn_canvas_gpu_flush(c,0))throw std::runtime_error(c->error);
 }catch(const std::exception& e){c->error=e.what();}
 return 1; // Never enter a CPU pixel fallback, including on a recorded error.
}
void reset(void *data)noexcept{auto *c=static_cast<alpha_saturn_canvas*>(data);try{GpuBatch b;b.kind=GpuBatch::Kind::RestoreNativeFromSource;int sw,sh,x,y;geometry(c,sw,sh,x,y);b.restoreGeometry={uint32_t(x),uint32_t(y),uint32_t(sw),uint32_t(sh)};c->pending.batches.push_back(std::move(b));}catch(const std::exception& e){c->error=e.what();}}
void parameters(alpha_saturn_canvas *c,GpuFrame& f){
 auto *s=c->machine;for(unsigned i=0;i<256;++i)f.params[i]=s->vdp2_reg[i];f.params[256]=c->width;f.params[257]=224;f.params[258]=s->fb_draw^1;f.params[260]=s->layer_mask?s->layer_mask:0x3f;
 f.params[269]=f.params[270]=1;int sw,sh,x,y;geometry(c,sw,sh,x,y);f.params[784]=uint32_t(x);f.params[785]=uint32_t(y);f.params[786]=sw;f.params[787]=sh;
 f.params[788]=alpha_saturn_loading_raster_intro(s)&&!alpha_saturn_title_art(s);
 // Original 4:3 intro: no shot-specific sprite movement or background zoom.
 f.params[790]=f.params[791]=0;
 f.params[789]=alpha_saturn_scene_layout(s,c->width,f.params[788]!=0);
 if(alpha_saturn_finish_plate(s,c->width)){
  // The complete 384-column effect replaces the stage's NBG1. Clear
  // the stage-specific scroll parameters for this presentation only.
  f.params[790]=1u;
  for(unsigned i=793;i<800;++i)f.params[i]=0;
 }else alpha_saturn_background_travel_params(s,c->width,f.params.data());
 unsigned scr=s->vdp2_reg[0x9a/2],cursor=0;f.params[262]=((s->vdp2_reg[0x9c/2]&7u)<<17)|(((s->vdp2_reg[0x9e/2]>>1)&0x7fffu)<<2);
 auto slotHas=[&](unsigned slot,unsigned code){for(unsigned bank=0;bank<4;++bank){unsigned reg=0x10+bank*4+(slot/4)*2;if(((s->vdp2_reg[reg/2]>>((3-(slot%4))*4))&15)==code)return true;}return false;};
 for(unsigned slot=0;slot<8;++slot){if((scr&1)&&slotHas(slot,12)){f.params[264]=cursor|((slot>=3u)<<20)|((slot>=2u)<<21);cursor+=4;}if((scr&0x100)&&slotHas(slot,13)){f.params[265]=cursor|((slot>=3u)<<20);cursor+=4;}}f.params[263]=cursor;
 f.width=c->width;f.height=224;f.field=s->frames;f.cycles=s->clk;
 f.sceneKey=(uint32_t(s->wram_h[0x5da75])<<24)|(uint32_t(s->wram_h[0x5da79])<<16)|(uint32_t(s->wram_h[0x5da7d])<<8)|s->wram_h[0x5da81];
}
}
extern "C" {
alpha_saturn_canvas *alpha_saturn_canvas_create(saturn *s){try{return s?new alpha_saturn_canvas(s):nullptr;}catch(...){return nullptr;}}
void alpha_saturn_canvas_destroy(alpha_saturn_canvas *c){if(bound==c)bound=nullptr;delete c;}
void alpha_saturn_canvas_bind(alpha_saturn_canvas *c){if(c){bound=c;saturn_vdp1_gpu_sink sink{c,enqueue,reset};vdp1_gpu_bind(c->machine,&sink);}}
void alpha_saturn_canvas_unbind(alpha_saturn_canvas *c){if(c){vdp1_gpu_bind(c->machine,nullptr);if(bound==c)bound=nullptr;}}
int alpha_saturn_canvas_matches(const alpha_saturn_canvas *c,char *e,size_t n){if(!c)return 0;if(!c->error.empty()){if(e&&n)std::snprintf(e,n,"%s",c->error.c_str());return 0;}return 1;}
int alpha_saturn_canvas_viewport(alpha_saturn_canvas *c,unsigned w){if(!c||(w!=384&&w!=512))return 0;if(c->width!=w)finishLayouts(c);if(c->presented&&c->width!=w){c->changingFormat=true;c->formattedBanks[0]=c->formattedBanks[1]=false;}c->width=w;reset(c);return c->error.empty();}
int alpha_saturn_canvas_gpu_configure(alpha_saturn_canvas *c,void *u,alpha_saturn_gpu_dispatch cb){if(!c||!cb)return 0;c->userdata=u;c->dispatch=cb;return 1;}
int alpha_saturn_canvas_gpu_flush(alpha_saturn_canvas *c,int present){
 if(!c||!c->error.empty()||!c->dispatch)return 0;
 if(!present&&c->pending.batches.empty()&&!c->pending.readback)return 1;
 try{finishLayouts(c);parameters(c,c->pending);c->pending.present=present!=0;
  // Restoring the original source banks does not rebuild their native HUD.
  // Hold the previous displayed image until the bank being shown has been
  // drawn at the new width; a freshly drawn back bank alone is insufficient.
  if(present&&c->changingFormat){if(c->formattedBanks[c->pending.params[258]&1u])c->changingFormat=false;else c->pending.present=false;}
  if(c->pending.present){c->presented=true;c->pending.backgrounds.assign(c->machine->vdp2_vram,c->machine->vdp2_vram+VDP2_VRAM_SZ);c->pending.palette.assign(c->machine->cram,c->machine->cram+CRAM_SIZE);}if(!c->dispatch(c->userdata,&c->pending))throw std::runtime_error("Direct3D submission failed or was cancelled");c->pending=GpuFrame{};return 1;}catch(const std::exception& e){c->error=e.what();return 0;}
}
void alpha_saturn_gpu_material_write(saturn *s,uint32_t a,unsigned size){if(!bound||bound->machine!=s||a<0x05c00000||a>=0x05c80000)return;unsigned first=(a-0x05c00000)/1024,last=std::min(511u,(a-0x05c00000+size-1)/1024);for(unsigned i=first;i<=last;++i)bound->dirty[i]=true;}
void alpha_saturn_gpu_framebuffer_read(saturn *s,uint32_t a,unsigned size){
 (void)size;auto *c=bound;if(!c||c->machine!=s||!c->sourceDirty||a<0x05c80000||a>=0x05d00000)return;
 c->pending.readback=true;
 // Feedback is hardware readback, never a software-generated framebuffer.
 try{finishLayouts(c);parameters(c,c->pending);c->pending.present=false;if(!c->dispatch||!c->dispatch(c->userdata,&c->pending)||c->pending.feedback.size()!=262144)throw std::runtime_error("Direct3D framebuffer readback failed");for(unsigned bank=0;bank<2;++bank)for(unsigned i=0;i<131072;++i){uint32_t v=c->pending.feedback[bank*131072+i];s->vdp1_fb[bank][i*2]=v>>8;s->vdp1_fb[bank][i*2+1]=v;}c->pending=GpuFrame{};c->sourceDirty=false;}catch(const std::exception& e){c->error=e.what();}
}
}
