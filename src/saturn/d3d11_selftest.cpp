#include "d3d11_selftest.h"
#include "gpu_startup_cache.h"
#include "hud_layout.h"
#include <algorithm>
#include <SDL3/SDL.h>
#include <fstream>
#include <cstdio>
#include <stdexcept>
namespace alpha::saturn {
namespace {
GpuFrame frame(unsigned width){
 GpuFrame f;f.width=width;f.backgrounds.resize(524288);f.palette.resize(4096);f.params[0]=0x8001;f.params[7]=0x1000;f.params[0xe0/2]=0x20;f.params[0xf0/2]=1;f.params[260]=0x3f;f.params[786]=352;f.params[787]=224;f.backgrounds[1]=31;
 GpuBatch clear;for(unsigned bank=0;bank<2;++bank){saturn_vk_vdp1_op op{};op.kind=SATURN_VK_VDP1_ERASE;op.target=bank;op.xy[2]=512;op.xy[3]=255;clear.source.push_back(op);clear.native.push_back(op);}f.batches.push_back(std::move(clear));return f;
}
saturn_vk_vdp1_op rectangle(int x,int y,unsigned w,unsigned h){saturn_vk_vdp1_op op{};op.kind=SATURN_VK_VDP1_QUAD;op.xy[0]=op.xy[6]=x;op.xy[2]=op.xy[4]=x+int(w)-1;op.xy[1]=op.xy[3]=y;op.xy[5]=op.xy[7]=y+int(h)-1;op.sys_x1=511;op.sys_y1=255;return op;}
uint32_t colour(unsigned p){auto r=p&31u,g=(p>>5)&31u,b=(p>>10)&31u;return 0xff000000|(((r<<3)|(r>>2))<<16)|(((g<<3)|(g>>2))<<8)|(b<<3)|(b>>2);}
void equal(uint32_t actual,uint32_t expected,const char *phase,unsigned x,unsigned y){if(actual!=expected){char e[240];std::snprintf(e,sizeof(e),"Direct3D hardware check '%s' differed at %u,%u: %08X / %08X",phase,x,y,actual,expected);throw std::runtime_error(e);}}
}
void gpuSelfTest(D3D11Video& video,const std::filesystem::path& report,bool force){
 const auto began=SDL_GetTicksNS();const std::string key=video.validationKey();std::filesystem::path cache;
 if(char *preferences=SDL_GetPrefPath("NativeRecomp","AlphaAnthology")){cache=std::filesystem::u8path(preferences)/"verified-gpu";SDL_free(preferences);}
 if(!force&&!cache.empty()&&startupVerified(cache,key)){std::fprintf(stderr,"DIRECT3D_SELFTEST cached key=%s\n",key.c_str());return;}
 video.startupProgress(75,"Checking graphics");
 std::filesystem::create_directories(report.parent_path());unsigned comparisons=0;
 try{
  for(unsigned width:{384u,512u}){
   video.startupProgress(width==384?77:80,"Checking graphics");
   auto f=frame(width);auto op=rectangle(10,10,16,16);op.flat=0x83e0;GpuBatch draw;draw.source.push_back(op);draw.native.push_back(op);f.batches.push_back(draw);f.readback=true;video.submit(f);auto pixels=video.readback();if(pixels.size()!=width*224||f.feedback.size()!=262144)throw std::runtime_error("Direct3D hardware readback dimensions changed");
   for(unsigned y=0;y<224;++y)for(unsigned x=0;x<width;++x){equal(pixels[y*width+x],x>=10&&x<26&&y>=10&&y<26?0xff00ff00:0xffff0000,"RGB rectangle",x,y);++comparisons;}
   equal(f.feedback[10*512+10],0x83e0,"guest framebuffer",10,10);++comparisons;
   video.verifyPresentation();
   f=frame(width);
   draw=GpuBatch{};
   op=rectangle(40,207,16,7);
   op.flat=0x83e0;
   draw.source.push_back(op);
   op.flip=ALPHA_HUD_SHADED_FILL;
   op.grda=op.flat;
   draw.native.push_back(op);
   f.batches.push_back(std::move(draw));
   f.readback=true;
   video.submit(f);
   pixels=video.readback();
   for(unsigned y=207;y<=213;++y){
    const auto expected=colour(alpha_power_meter_shade(0x83e0,5,y-207,6));
    for(unsigned x=40;x<56;++x){equal(pixels[y*width+x],expected,"power meter gradient",x,y);++comparisons;}
   }
   equal(f.feedback[207*512+40],0x83e0,"unmodified game meter",40,207);++comparisons;
   f=frame(width);
   f.params[0xe0/2]=0x25;
   f.palette[0x1d2*2]=0x03;f.palette[0x1d2*2+1]=0x9f;
   draw=GpuBatch{};
   for(unsigned side:{0u,1u}){
    const int x=side?int(width)-96:64;
    auto fill=rectangle(x,22,31,6);
    fill.xy[2]=fill.xy[0];fill.xy[3]=fill.xy[5];
    fill.xy[6]=fill.xy[4];fill.xy[7]=fill.xy[1];
    fill.colr=fill.flat=0x1d2;fill.pmod=0x08c0;
    draw.source.push_back(fill);
    fill.flip=ALPHA_HUD_MAX_YELLOW_FILL;fill.grda=side;
    draw.native.push_back(fill);
   }
   f.batches.push_back(std::move(draw));f.readback=true;
   video.submit(f);pixels=video.readback();
   for(unsigned side:{0u,1u}){
    const unsigned x=side?width-96:64;
    for(unsigned column=0;column<31;++column){
     const unsigned fromOutside=side?30-column:column;
     const auto expected=colour(alpha_max_yellow_fill(fromOutside,31,side));
     equal(pixels[24*width+x+column],expected,"MAX horizontal yellow fill",x+column,24);
     equal(f.feedback[24*512+x+column],0x1d2,"original yellow pen",x+column,24);
     comparisons+=2;
    }
   }
   f=frame(width);f.params[0xe2/2]=0x20;draw=GpuBatch{};op=rectangle(10,10,16,16);op.flat=0x7fe;draw.source.push_back(op);draw.native.push_back(op);f.batches.push_back(draw);video.submit(f);pixels=video.readback();for(unsigned y=10;y<26;++y)for(unsigned x=10;x<26;++x){equal(pixels[y*width+x],0xff7f0000,"sprite shadow",x,y);++comparisons;}
   // Two draws use the same texture address with different draw-time bytes.
   // This catches a deferred upload overwriting an earlier primitive.
   f=frame(width);for(unsigned i=1;i<=2;++i){unsigned p=i==1?0x7c00:0x7fff;f.palette[(0x120+i)*2]=p>>8;f.palette[(0x120+i)*2+1]=p;GpuBatch batch;batch.material.push_back({0x1000,std::vector<uint8_t>(128,uint8_t(i*17))});op=rectangle(i==1?10:40,10,16,16);op.textured=1;op.chr=0x1000;op.tw=op.th=16;op.colr=0x120;op.pmod=0x80;batch.source.push_back(op);batch.native.push_back(op);f.batches.push_back(std::move(batch));}video.submit(f);pixels=video.readback();
   for(unsigned y=10;y<26;++y)for(unsigned x=10;x<56;++x){uint32_t expected=x<26?0xff0000ff:x>=40?0xffffffff:0xffff0000;equal(pixels[y*width+x],expected,"ordered indexed textures",x,y);++comparisons;}
  }
  // The left ROUND extension samples the original edge column, retaining
  // its own palette rather than the differently coloured right-hand cap.
  for(unsigned width:{384u,512u}){
   auto f=frame(width);GpuBatch batch;std::vector<uint8_t> texture(16*16*2);
   for(unsigned y=0;y<16;++y)for(unsigned x=0;x<16;++x){unsigned c=0x8000u|x|((y+1)<<5);texture[(y*16+x)*2]=c>>8;texture[(y*16+x)*2+1]=c;}
   batch.material.push_back({0x2000,texture});
   for(unsigned n=0;n<2;++n){auto op=rectangle(8+n*32,8,16,16);op.chr=0x2000;op.tw=op.th=16;op.textured=1;op.pmod=0xa8;op.flip=n?0:1u<<24;batch.native.push_back(op);}
   f.batches.push_back(std::move(batch));video.submit(f);auto pixels=video.readback();
   for(unsigned y=0;y<16;++y)for(unsigned x=0;x<16;++x){equal(pixels[(8+y)*width+8+x],colour(0x8000u|((y+1)<<5)),"ROUND left edge column",x,y);equal(pixels[(8+y)*width+40+x],colour(0x8000u|x|((y+1)<<5)),"ordinary sprite columns retained",x,y);comparisons+=2;}
  }
  // Distinct lower/upper CRAM entries catch the exact captured compiler
  // error: slot 2047 must not alias 1023 in RAMCTL's 2048-colour mode.
  for(unsigned width:{384u,512u})for(unsigned mode:{0u,1u,2u}){
   video.startupProgress(83+(width==512?3:0)+mode,"Checking graphics");
   auto f=frame(width);f.params[7]=mode<<12;
   for(unsigned index:{1023u,2047u}){unsigned p=index==1023?0x3232u:0x0842u;f.palette[index*2]=p>>8;f.palette[index*2+1]=p;}
   if(mode==2){f.palette[4092]=0x80;f.palette[4093]=0x33;f.palette[4094]=0x77;f.palette[4095]=0xaa;}
   GpuBatch batch;for(unsigned index:{1023u,2047u}){auto op=rectangle(index==1023?16:64,24,16,16);op.flat=index;batch.source.push_back(op);batch.native.push_back(op);}f.batches.push_back(std::move(batch));video.submit(f);auto pixels=video.readback();
   for(unsigned y=24;y<40;++y)for(unsigned x=0;x<16;++x){equal(pixels[y*width+16+x],mode==2?0xffaa7733u:colour(0x3232),"CRAM lower bank",x,y);equal(pixels[y*width+64+x],mode==2?0xffaa7733u:mode==1?colour(0x0842):colour(0x3232),"CRAM upper bank/mode alias",x,y);comparisons+=2;}
  }
  // Real bitmap backgrounds: BMPNA banks use 256-entry units, while line
  // scroll wraps X independently from Y at both sides of the wider canvas.
  for(unsigned width:{384u,512u}){
   video.startupProgress(width==384?90:92,"Checking graphics");
   auto bitmap=frame(width);bitmap.params[0x20/2]=0x101;bitmap.params[0x28/2]=2;
   bitmap.params[0x2c/2]=3;bitmap.params[0xf8/2]=1;
   bitmap.params[0x78/2]=bitmap.params[0x7c/2]=1;
   bitmap.params[0x9a/2]=2;bitmap.params[0xa0/2]=3;
   const int origin=(int(width)-352)/2;bitmap.params[784]=unsigned(origin);
   for(unsigned y=0;y<256;++y)for(unsigned x=0;x<512;x+=2)
    bitmap.backgrounds[y*256+x/2]=uint8_t((((x+y)&15u)<<4)|((x+1+y)&15u));
   for(unsigned y=0;y<224;++y){
    uint32_t value=((uint32_t(int(y)*13-192)<<8)&0x7ffffu)<<8;
    for(unsigned n=0;n<4;++n)bitmap.backgrounds[0x60000+y*4+n]=uint8_t(value>>(24-n*8));
   }
   for(unsigned i=0;i<16;++i){unsigned p=((i*2)&31u)|(((i*5)&31u)<<5)|((i&31u)<<10);bitmap.palette[(0x300+i)*2]=p>>8;bitmap.palette[(0x300+i)*2+1]=p;}
   video.submit(bitmap);auto pixels=video.readback();
   for(unsigned y=0;y<224;++y)for(unsigned x=0;x<width;++x){
    unsigned tx=unsigned(int(x)-origin+int(y)*13-192)&511u,i=(tx+y)&15u;
    unsigned p=((i*2)&31u)|(((i*5)&31u)<<5)|((i&31u)<<10);
    equal(pixels[y*width+x],colour(p),"bitmap palette/line-scroll wrap",x,y);++comparisons;
   }
  }
  // Mode menu: magnify only its original 384-wide background uniformly.
  // The bitmap's +16 scroll is retained; the foreground stays unscaled.
  {
   auto menu=frame(512);menu.params[784]=80;menu.params[789]=2;
   menu.params[0x20/2]=1;menu.params[0x28/2]=2;menu.params[0x3c/2]=2;
   menu.params[0xf8/2]=1;
   menu.params[0x2c/2]=4;menu.params[0x70/2]=16;
   for(unsigned y=0;y<256;++y)for(unsigned x=0;x<512;x+=2){auto index=[&](unsigned sx){return 1u+(sx/13+y/7)%15u;};menu.backgrounds[0x40000+y*256+x/2]=uint8_t((index(x)<<4)|index(x+1));}
   for(unsigned i=1;i<16;++i){unsigned p=((i*2)&31u)|(((i*5)&31u)<<5)|((i&31u)<<10);menu.palette[(0x400+i)*2]=p>>8;menu.palette[(0x400+i)*2+1]=p;}
   GpuBatch batch;auto text=rectangle(200,40,64,16);text.flat=0x83e0;batch.native.push_back(text);menu.batches.push_back(std::move(batch));video.submit(menu);auto pixels=video.readback();
   for(unsigned y=0;y<224;++y)for(unsigned x=0;x<512;++x){unsigned sx=x*3/4,sy=17+y*3/4,i=1u+(sx/13+sy/7)%15u,p=((i*2)&31u)|(((i*5)&31u)<<5)|((i&31u)<<10);equal(pixels[y*512+x],x>=200&&x<264&&y>=40&&y<56?0xff00ff00u:colour(p),"mode menu background zoom",x,y);++comparisons;}
   // A distant battle layer uses the original scroll and dot scale on the
   // wider canvas. Neither its rows nor its independent foreground may zoom.
   menu.params[789]=0;menu.params[792]=1;video.submit(menu);pixels=video.readback();
   for(unsigned y=0;y<224;++y)for(unsigned x=0;x<512;++x){unsigned sx=(x+512-80+16)&511u,sy=y,i=1u+(sx/13+sy/7)%15u,p=((i*2)&31u)|(((i*5)&31u)<<5)|((i&31u)<<10);equal(pixels[y*512+x],x>=200&&x<264&&y>=40&&y<56?0xff00ff00u:colour(p),"distant stage native dot scale",x,y);++comparisons;}
   // Native far-plane travel is fitted to authored art, without reflection.
   // Keep the foreground and all rows at their original coordinates/scale.
   menu.params[0x20/2]=2;menu.params[0x28/2]=0x200;
   menu.params[0x3c/2]=0x20;menu.params[0xf8/2]=0x100;
   menu.params[0x2c/2]=0x400;menu.params[794]=16u|(496u<<16);
   menu.params[795]=32u|(128u<<16);
   for(unsigned scroll:{32u,80u,128u}){
    menu.params[0x80/2]=scroll;video.submit(menu);pixels=video.readback();
    for(unsigned y=0;y<224;++y)for(unsigned x=0;x<512;++x){unsigned sx=std::clamp(x,16u,495u),sy=y,i=1u+(sx/13+sy/7)%15u,p=((i*2)&31u)|(((i*5)&31u)<<5)|((i&31u)<<10);equal(pixels[y*512+x],x>=200&&x<264&&y>=40&&y<56?0xff00ff00u:colour(p),"bounded native background travel",x,y);++comparisons;}
   }
  }
  // Title-only backdrop extension: unused tile/bitmap data and old sprites
  // outside the authored 352-wide picture cannot leak into the new margins.
  {
   auto title=frame(512);title.params[784]=80;title.params[789]=1;
   title.params[0x20/2]=2;title.params[0x28/2]=0x0200;title.params[0xf8/2]=0x0100;
   title.params[0x88/2]=title.params[0x8c/2]=1;
   for(unsigned y=0;y<256;++y)for(unsigned x=0;x<512;x+=2)title.backgrounds[y*256+x/2]=x<352?0x11:0x22;
   title.palette[2]=0x03;title.palette[3]=0xe0;title.palette[4]=0x7c;title.palette[5]=0;
   GpuBatch batch;auto outside=rectangle(0,30,16,16);outside.flat=0x801f;batch.native.push_back(outside);auto centre=rectangle(200,30,16,16);centre.flat=0xffff;batch.native.push_back(centre);title.batches.push_back(std::move(batch));video.submit(title);auto pixels=video.readback();
   for(unsigned y=0;y<224;++y)for(unsigned x=0;x<512;++x){equal(pixels[y*512+x],x>=200&&x<216&&y>=30&&y<46?0xffffffff:0xff00ff00,"title backing/foreground bounds",x,y);++comparisons;}
  }
  // Full 4:3 intro for either selected format, including startup overscan.
  for(unsigned variant:{0u,1u,2u}){
   const unsigned width=variant?512u:384u,sourceWidth=variant==2?320u:352u;auto intro=frame(width);unsigned origin=(width-sourceWidth)/2;intro.params[784]=origin;intro.params[788]=1;
   if(variant==2){intro.params[785]=std::uint32_t(-8);intro.params[786]=320;intro.params[787]=240;}
   GpuBatch batch;auto op=rectangle(origin,28,sourceWidth,168);op.flat=0x83e0;batch.native.push_back(op);intro.batches.push_back(std::move(batch));video.submit(intro);video.verifyIntroPresentation();
  }
  // Odd-byte stores may straddle three hardware pixels. They must preserve
  // the untouched byte lanes and retain their big-endian bus ordering.
  auto memory=frame(512);memory.readback=true;memory.present=false;GpuBatch store;saturn_vk_vdp1_op word{};word.kind=SATURN_VK_VDP1_FB_WRITE;word.chr=21;word.tw=4;word.flat=0x1234abcd;store.source.push_back(word);memory.batches.push_back(std::move(store));video.submit(memory);equal(memory.feedback[10],0x0012,"unaligned framebuffer store",10,0);equal(memory.feedback[11],0x34ab,"unaligned framebuffer store",11,0);equal(memory.feedback[12],0xcd00,"unaligned framebuffer store",12,0);comparisons+=3;
  // Hidden framebuffer work must retain the displayed intro and its aspect.
  video.verifyIntroPresentation();
  // Extend the life-meter frame by inserting its verified flat strips;
  // central details and caps must keep their original pixel width.
  auto f=frame(512);GpuBatch batch;GpuBatch::Patch texture{0x2000,std::vector<uint8_t>(288*24*2)};for(unsigned y=0;y<24;++y)for(unsigned x=0;x<288;++x){unsigned p=0x8000|((x&31)<<0)|(((x>>3)&31)<<5)|(((y+1)&31)<<10);texture.bytes[(y*288+x)*2]=p>>8;texture.bytes[(y*288+x)*2+1]=p;}batch.material.push_back(std::move(texture));auto op=rectangle(32,8,448,24);op.textured=1;op.tw=288;op.th=24;op.chr=0x2000;op.pmod=0xa8;op.flip=9<<20;batch.native.push_back(op);f.batches.push_back(std::move(batch));video.submit(f);auto pixels=video.readback();
  for(unsigned y=0;y<24;++y)for(unsigned x=0;x<448;++x){unsigned tx=x<64?x:x<144?63:x<304?x-80:x<384?223:x-160;unsigned p=0x8000|(tx&31)|(((tx>>3)&31)<<5)|(((y+1)&31)<<10);equal(pixels[(y+8)*512+x+32],colour(p),"native HUD frame strips",x,y);++comparisons;}
  // Indexed backings contain portrait-side artwork as well as a two-dot
  // damage checker. Assert the visible regions independently of the shader's
  // piecewise address formula, including the mirrored right-hand texture.
  f=frame(512);batch=GpuBatch{};
  GpuBatch::Patch lut{0x1000,std::vector<uint8_t>(32)};
  for(unsigned i=0;i<16;++i){unsigned p=0x8000u|i|(i<<5)|(i<<10);lut.bytes[i*2]=p>>8;lut.bytes[i*2+1]=p;}
  GpuBatch::Patch indexed{0x2000,std::vector<uint8_t>(192*22/2)};
  for(unsigned y=0;y<22;++y)for(unsigned x=0;x<192;++x){unsigned i=x>=142?1+(x+y)%7:x>=16?9+((x+y)&1):11+(x/4+y)%4;indexed.bytes[(y*192+x)/2]|=uint8_t(i<<((x&1)?0:4));}
  batch.material.push_back(std::move(lut));batch.material.push_back(std::move(indexed));
  for(unsigned side=0;side<2;++side){op=rectangle(side?256:-16,64,272,22);op.textured=1;op.tw=192;op.th=22;op.chr=0x2000;op.colr=0x200;op.pmod=0x888;op.flip=((7u+side)<<20)|(side^1u);batch.native.push_back(op);}
  f.batches.push_back(std::move(batch));video.submit(f);pixels=video.readback();
  for(unsigned y=0;y<22;++y)for(unsigned x=0;x<512;++x){unsigned i;
   if(x<34)i=1+(175-x+y)%7;
   else if(x<240)i=9+((175-x+y)&1);
   else if(x<256)i=11+((255-x)/4+y)%4;
   else if(x<272)i=11+((x-256)/4+y)%4;
   else if(x<478)i=9+((x+y)&1);
   else i=1+(x-336+y)%7;
   equal(pixels[(y+64)*512+x],colour(0x8000u|i|(i<<5)|(i<<10)),"HUD portrait backing and checker",x,y);++comparisons;
  }
  f=frame(512);f.params[0]=0;video.submit(f);pixels=video.readback();for(auto p:pixels){equal(p,0xff000000,"display disable",0,0);++comparisons;}
  std::ofstream out(report,std::ios::binary|std::ios::trunc);if(!out)throw std::runtime_error("Cannot write GPU hardware report");out<<"{\"passed\":true,\"hardware_executed\":true,\"pixel_comparisons\":"<<comparisons<<",\"native_widths\":[384,512],\"cram_2048_upper_bank\":true,\"cram_mode_aliases\":true,\"intro_normal_full_frame\":true,\"intro_wide_cover_zoom\":false,\"intro_full_frame_4_3\":true,\"hidden_work_retains_display_aspect\":true,\"ordered_texture_changes\":true,\"guest_framebuffer_readback\":true,\"hud_strip_mapping\":true,\"bitmap_palette_line_scroll_wrap\":true,\"mode_menu_background_zoom\":true,\"display_disable\":true,\"full_game_acceptance\":false}\n";if(!out)throw std::runtime_error("Cannot finish GPU hardware report");
  bool stored=!cache.empty()&&saveStartupVerified(cache,key);video.startupProgress(100,"Ready");
  std::fprintf(stderr,"DIRECT3D_SELFTEST passed comparisons=%u report=%s key=%s stored=%d elapsed_ms=%.3f\n",comparisons,report.string().c_str(),key.c_str(),int(stored),double(SDL_GetTicksNS()-began)/1e6);
 }catch(...){video.captureStartupFailure(report.parent_path());std::ofstream out(report,std::ios::binary|std::ios::trunc);if(out)out<<"{\"passed\":false,\"hardware_executed\":true,\"pixel_comparisons_before_failure\":"<<comparisons<<",\"details\":\"See AlphaSaturnGPU.log and saturn-gpu-startup.agpu for the shader or pixel failure\"}\n";throw;}
}
}
