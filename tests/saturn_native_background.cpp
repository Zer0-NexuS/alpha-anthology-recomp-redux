// Private known-image contract and full original scroll interval sweep.
// Never linked into the Windows player or reported as Windows GPU performance.
#define ALPHA_COMPOSITION_LIBRARY
#include "saturn_composition_shader.cpp"
#include "background_travel.h"
#include "scene_layout.h"
#include <memory>
static uint pixel(unsigned x,unsigned y){unsigned i=1+(x/13+y/7)%15;unsigned p=((i*2)&31)|(((i*5)&31)<<5)|((i&31)<<10);return argb(rgb555(p));}
static bool sagat_registration(){
 // Captured bases and scanline phases at the two walls and the center.
 const int cases[][3]={{336,392,14563},{460,461,455},{592,535,-14564}};
 regs.fill(0);
 regs[0x9a/2]=2;
 regs[0xa0/2]=3;
 regs[0xa2/2]=0x9380;
 regs[784]=80;
 regs[793]=SAGAT_BACKGROUND;
 auto *bytes=reinterpret_cast<uint8_t*>(v2ram.data());
 for(const auto& field:cases){
  regs[0x70/2]=field[0];
  uint offset=(uint(field[2])&0x7ffffu)<<8;
  for(unsigned shift=0;shift<4;++shift)bytes[0x72700+shift]=offset>>(24-8*shift);
  // Deliberately displace the ornament layer by the observed replay error.
  const int decoration=(field[1]+7)*256;
  for(int x=-80;x<432;++x){
   const int native=decoration+x*256;
   regs[256]=512;
   if(background_travel_x(1,decoration,x,native)!=(field[0]+x)*256+field[2])return false;
   regs[256]=384;
   if(background_travel_x(1,decoration,x,native)!=native)return false;
  }
 }
 return true;
}

static bool narrow_sky_edges(){
 regs.fill(0);
 regs[256]=512;
 regs[784]=80;
 regs[793]=SAGAT_BACKGROUND;
 regs[796]=32u|(480u<<16);
 regs[797]=62u|(97u<<16);
 for(int scroll=60;scroll<=104;++scroll){
  int previous=-256;
  for(int x=-80;x<432;++x){
   const int actual=background_travel_x(2,scroll*256,x,(scroll+x)*256);
   if(actual<32*256||actual>=480*256)return false;
   // The sample advances exactly one dot on either side of the covered join.
   if(x!=-80&&x!=176&&actual-previous!=256)return false;
   previous=actual;
  }
 }
 regs[793]=regs[796]=0;
 for(int scroll=60;scroll<=104;++scroll){
  for(int x=-80;x<432;++x){
   const int texel=scroll+x;
   if(background_travel_x(2,scroll*256,x,texel*256)!=texel*256)return false;
  }
 }
 return true;
}

static bool t_hawk_cloud_travel(){
 regs.fill(0);
 regs[256]=512;
 regs[784]=80;
 regs[793]=T_HAWK_CLOUDS;
 regs[794]=286u|(290u<<16);
 regs[795]=302u|(369u<<16);
 int previous=286*256;
 for(int scroll=301*256;scroll<=370*256;++scroll){
  const int first=background_travel_x(1,scroll,-80,scroll-80*256);
  const int last=background_travel_x(1,scroll,431,scroll+431*256);
  if(first<previous||first>290*256||last>=752*256||last-first!=511*227)return false;
  for(int layer:{0,2,3}){
   if(background_travel_x(layer,scroll,431,scroll+431*256)!=scroll+431*256)return false;
   if(background_travel_y(layer,96)!=96)return false;
  }
  previous=first;
 }
 if(previous!=290*256||background_travel_y(1,160)!=160)return false;
 regs[256]=384;
 return background_travel_x(1,336*256,0,336*256)==336*256&&background_travel_y(1,96)==96;
}

static bool dhalsim_temple_travel(){
 regs.fill(0);
 regs[256]=512;
 regs[784]=80;
 alpha_saturn_background_stage_params(0x1f1cc7cbu,regs.data());
 int previous=48*256;
 for(int scroll=74*256;scroll<=101*256;++scroll){
  const int first=background_travel_x(2,scroll,-80,scroll-80*256);
  const int last=background_travel_x(2,scroll,431,scroll+431*256);
  if(first<previous||first>52*256||last>=480*256||last-first!=511*214)return false;
  if(background_travel_x(0,scroll,431,scroll+431*256)!=scroll+431*256 ||
     background_travel_y(0,96)!=96)return false;
  previous=first;
 }
 if(previous!=52*256||background_travel_y(2,176)!=176)return false;
 regs[256]=384;
 return background_travel_x(2,88*256,0,88*256)==88*256&&background_travel_y(2,96)==96;
}

static bool bounded_distant_layer(uint32_t stage,int layer,int first,int width,int from,int to,int step){
 regs.fill(0);
 regs[256]=512;
 regs[784]=80;
 alpha_saturn_background_stage_params(stage,regs.data());
 int previous=first*256;
 for(int scroll=(from-1)*256;scroll<=(to+1)*256;++scroll){
  const int left=background_travel_x(layer,scroll,-80,scroll-80*256);
  const int right=background_travel_x(layer,scroll,431,scroll+431*256);
  if(left<previous||left>(first+4)*256||right>=(first+width)*256||right-left!=511*step)return false;
  for(int near=0;near<4;++near)
   if(near!=layer&&background_travel_x(near,scroll,431,scroll+431*256)!=scroll+431*256)return false;
  previous=left;
 }
 if(previous!=(first+4)*256||background_travel_y(layer,160)!=160)return false;
 regs[256]=384;
 return background_travel_x(layer,from*256,0,from*256)==from*256&&background_travel_y(layer,96)==96;
}

static bool sodom_window_travel(){
 regs.fill(0);
 regs[256]=512;
 regs[784]=80;
 alpha_saturn_background_stage_params(0x62b7537du,regs.data());
 int previous=2*256;
 for(int camera=352;camera<=566;++camera){
  regs[0x90/2]=camera;
  const int anchor=(camera+432)*256;
  const int skyline=anchor+(460-camera)*16;
  const int relative=background_travel_x(3,skyline,0,skyline)-anchor;
  if(relative>previous||relative<-2*256||relative>2*256)return false;
  if(background_travel_x(3,skyline,431,skyline+431*256)!=anchor+relative+431*256)return false;
  for(int layer=0;layer<3;++layer)
   if(background_travel_x(layer,camera*256,0,camera*256)!=camera*256)return false;
  previous=relative;
 }
 regs[256]=384;
 return previous==-2*256&&background_travel_x(3,892*256,0,892*256)==892*256;
}

static bool map_layout(){
 auto s=std::make_unique<saturn>();
 s->wram_h[0x5da75]=1;s->wram_h[0x5da79]=2;s->wram_h[0x5da7d]=1;s->wram_h[0x5da81]=1;
 const bool map=alpha_saturn_map_foreground(s.get(),512);
 if(!map||alpha_saturn_map_foreground(s.get(),384)||alpha_saturn_profile_foreground(s.get(),512))return false;
 saturn_vk_vdp1_op cell{};
 cell.kind=SATURN_VK_VDP1_QUAD;cell.textured=1;cell.tw=cell.th=16;cell.pmod=0x0880;
 cell.sys_x1=431;cell.colr=0x7030;cell.xy[0]=64;cell.xy[1]=8;
 alpha_saturn_route_geometry(&cell,map,0);
 if(cell.xy[0]!=0||cell.xy[1]!=8)return false;
 cell.colr=0x70d0;cell.xy[0]=416;cell.xy[1]=34;
 alpha_saturn_route_geometry(&cell,map,0);
 if(cell.xy[0]!=480||cell.xy[1]!=34||cell.sys_x1!=511)return false;
 cell.colr=0x5100;cell.xy[0]=80;
 alpha_saturn_route_geometry(&cell,map,0);
 if(cell.xy[0]!=80)return false;
 cell.colr=0x5110;cell.chr=0x68180;cell.xy[0]=445;
 saturn_vk_vdp1_op copies[4];
 if(alpha_saturn_map_line_extensions(&cell,copies)!=4||copies[0].xy[0]!=461||copies[3].xy[0]!=509)return false;
 s->wram_h[0x5da81]=0;
 const bool profile=alpha_saturn_profile_foreground(s.get(),512);
 if(!profile||alpha_saturn_profile_foreground(s.get(),384)||alpha_saturn_map_foreground(s.get(),512))return false;
 cell.colr=0x7010;cell.xy[0]=416;
 alpha_saturn_route_geometry(&cell,0,profile);
 return cell.xy[0]==480;
}

int main(){uint64_t compared=0,motion=0;unsigned frames=0;
 for(unsigned w:{384u,512u})for(unsigned source:{320u,352u})for(unsigned scroll:{32u,80u,128u}){
  regs.fill(0);v2ram.fill(0);cram.fill(0);fb.fill(0);meshfb.fill(0);rotation_bank=0;
  regs[0]=0x8001;regs[7]=0x1000;regs[256]=w;regs[257]=224;regs[260]=0x3f;regs[269]=regs[270]=1;
  unsigned origin=(w-source)/2;regs[784]=origin;regs[786]=source;regs[787]=224;
  regs[0x20/2]=2;regs[0x28/2]=0x200;regs[0x3c/2]=0x20;regs[0xf8/2]=0x100;regs[0x2c/2]=0x400;regs[0x80/2]=scroll;
  regs[0xe0/2]=0x20;regs[0xf0/2]=7;
  auto *bytes=reinterpret_cast<uint8_t*>(v2ram.data());bytes[1]=31;
  auto *pal=reinterpret_cast<uint8_t*>(cram.data());
  for(unsigned i=1;i<16;++i){unsigned p=((i*2)&31)|(((i*5)&31)<<5)|((i&31)<<10);pal[(0x400+i)*2]=p>>8;pal[(0x400+i)*2+1]=p;}
  for(unsigned y=0;y<256;++y)for(unsigned x=0;x<512;x+=2){auto index=[&](unsigned sx){return 1u+(sx/13+y/7)%15u;};bytes[0x40000+y*256+x/2]=(index(x)<<4)|index(x+1);}
  for(unsigned y=40;y<56;++y)for(unsigned x=200;x<264;++x)fb[y*512+x]=0x83e0;
  scanout.width=w;scanout.pixels.resize(w*224);
  for(unsigned y=0;y<224;++y)for(unsigned x=0;x<w;++x){hlsl_compose(uint3(x,y,0));int sx=int(x)-int(origin)+int(scroll);uint expected=pixel(unsigned(sx)&511u,y);
   if(x>=200&&x<264&&y>=40&&y<56)expected=0xff00ff00u;
   uint actual=argb(scanout.pixels[y*w+x].rgb);++compared;
   if(actual!=expected){std::fprintf(stderr,"BACKGROUND_FAIL w=%u source=%u scroll=%u x=%u y=%u got=%08x want=%08x\n",w,source,scroll,x,y,actual,expected);return 1;}
  }++frames;
 }
 for(const auto& p:alpha_saturn_background_profiles){
  regs.fill(0);regs[256]=512;regs[784]=80;regs[794+(p.layer-1)*2]=p.left|(p.right<<16);regs[795+(p.layer-1)*2]=p.lo|(p.hi<<16);
  int previous=-1;
  for(int scroll=int(p.lo*256);scroll<=int(p.hi*256);++scroll){
   int left=background_travel_x(p.layer,scroll,-80,scroll-80*256);
   int right=background_travel_x(p.layer,scroll,431,scroll+431*256);
   if(left<int(p.left*256)||right>=int(p.right*256)||right<left||(previous>=0&&(left<previous||left-previous>1))){std::fprintf(stderr,"TRAVEL_FAIL code=%08x scroll=%d left=%d right=%d previous=%d\n",p.code,scroll,left,right,previous);return 1;}
   previous=left;++motion;
  }
 }
 if(!sagat_registration()||!narrow_sky_edges()||!t_hawk_cloud_travel()||!dhalsim_temple_travel()||
    !bounded_distant_layer(0x6dbcc99eu,1,256,512,293,378,254)||!sodom_window_travel()){
  std::fprintf(stderr,"Statue registration, sky boundaries, or cloud isolation failed\n");
  return 1;
 }
 if(!map_layout()){std::fprintf(stderr,"Saturn map/profile geometry failed\n");return 1;}
 std::printf("{\"passed\":true,\"frames\":%u,\"pixel_comparisons\":%llu,\"fixed_fraction_scroll_checks\":%llu,\"native_dot_and_row_scale\":true,\"monotonic_bounded_travel\":true,\"sagat_statue_registered\":true,\"sagat_native_stride_sky_edges\":true,\"native_texels_at_retail_edges\":true,\"foreground_marker_unchanged\":true,\"t_hawk_cloud_travel\":true,\"dhalsim_temple_travel\":true,\"vega_far_plane_travel\":true,\"sodom_decoration_travel\":true,\"saturn_map_profile_layout\":true,\"original_4_3_preserved\":true,\"windows_gpu_execution\":false}\n",frames,(unsigned long long)compared,(unsigned long long)motion);
}
