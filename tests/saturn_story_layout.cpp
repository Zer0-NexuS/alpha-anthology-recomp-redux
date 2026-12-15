// Palette/scene isolation checks from a real captured story graphics state.
extern "C" {
#include "story_layout.h"
}
#include <array>
#include <cstdio>
#include <fstream>
#include <memory>
#include <cstring>
int main(int argc,char **argv){
 if(argc!=2)return 2;auto s=std::make_unique<saturn>();std::ifstream in(argv[1],std::ios::binary);in.read(reinterpret_cast<char*>(s.get()),sizeof(*s));if(!in)return 2;
 saturn_vk_vdp1_op op{};op.kind=SATURN_VK_VDP1_QUAD;op.textured=1;op.tw=op.th=16;op.pmod=0x880;op.chr=0x6b200;op.sys_x1=op.usr_x1=511;op.sys_y1=op.usr_y1=223;
 unsigned checked=0;std::array<saturn_vk_vdp1_op,8> out;
 for(unsigned colour=0;colour<65536;++colour)for(unsigned side=0;side<2;++side){
  op.colr=colour;op.xy[0]=op.xy[6]=side?432:64;op.xy[2]=op.xy[4]=op.xy[0]+15;op.xy[1]=op.xy[3]=0;op.xy[5]=op.xy[7]=15;
  if(alpha_story_container_extensions(s.get(),512,&op,out.data())!=4)return 3;
  for(unsigned i=0;i<4;++i){auto unchanged=out[i];unchanged.flip&=~(13u<<20);for(unsigned j=0;j<8;j+=2)unchanged.xy[j]-=(side?1:-1)*int(i+1)*16;if(std::memcmp(&unchanged,&op,sizeof(op)))return 4;}
  if(out[3].xy[side?2:0]!=(side?511:0))return 5;
  if(alpha_story_container_extensions(s.get(),384,&op,out.data()))return 6;
  ++checked;
 }
 s->wram_h[0x5da79]=1;if(alpha_story_container_extensions(s.get(),512,&op,out.data()))return 7;s->wram_h[0x5da79]=2;
 // Neighbouring character/language artwork must not gate the common frame.
 s->vdp1_vram[0x6b081]^=1;if(alpha_story_container_extensions(s.get(),512,&op,out.data())!=4)return 8;
 s->vdp1_vram[0x6b200]^=1;if(alpha_story_container_extensions(s.get(),512,&op,out.data()))return 9;
 std::printf("{\"passed\":true,\"colour_word_side_cases\":%u,\"original_palette_priority_mesh_retained\":true,\"normal_format_unchanged\":true,\"different_scene_rejected\":true,\"changed_template_rejected\":true,\"windows_gpu_execution\":false}\n",checked);
}
