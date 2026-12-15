// Bounded graphics-only replay. No guest CPU or scheduler is resumed.
#define ALPHA_COMPOSITION_LIBRARY
#include "saturn_composition_shader.cpp"
extern "C" {
#include "canvas.h"
#include "intro_layout.h"
}
#include <memory>
struct Replay {
 saturn *s;unsigned width,origin;bool intro;unsigned moved=0;
 std::array<std::vector<uint8_t>,4> image;
 explicit Replay(saturn *machine,unsigned w,bool active):s(machine),width(w),origin((w-352)/2),intro(active){for(auto& b:image)b.resize(2*VDP1_FB_SZ);}
 void native(saturn_vk_vdp1_op& op){for(unsigned n=0;n<8;n+=2)op.xy[n]+=int(origin);op.sys_x1=op.sys_x1>=351?int(width)-1:op.sys_x1+int(origin);if(op.usr_x0<=0&&op.usr_x1>=351){op.usr_x0=0;op.usr_x1=int(width)-1;}else{op.usr_x0+=int(origin);op.usr_x1+=int(origin);}if(!op.textured&&op.xy[0]==int(origin)&&op.xy[2]==int(origin)+351){op.xy[0]=op.xy[6]=0;op.xy[2]=op.xy[4]=int(width)-1;}}
 static int draw(void *data,const saturn_vk_vdp1_op *input){auto& r=*static_cast<Replay*>(data);if(input->kind!=SATURN_VK_VDP1_QUAD&&input->kind!=SATURN_VK_VDP1_LINE)return 1;auto a=*input,b=*input;bool moved=alpha_intro_kanji_geometry(r.s,r.width,r.intro,&b);r.moved+=moved;r.native(a);r.native(b);const unsigned bank=input->target*VDP1_FB_SZ;alpha_saturn_canvas_raster(r.s,r.image[0].data()+bank,r.image[1].data()+bank,&a);alpha_saturn_canvas_raster(r.s,r.image[2].data()+bank,r.image[3].data()+bank,&b);return 1;}
};
static void ppm(const std::string& path,const std::vector<uint>& image,unsigned width){std::ofstream out(path,std::ios::binary);out<<"P6\n"<<width<<" 224\n255\n";for(auto c:image){char b[]{char(c>>16),char(c>>8),char(c)};out.write(b,3);}}
int main(int argc,char **argv){
 if(argc<2)return 2;unsigned cases=0;uint64_t normalErrors=0,changedPixels=0,scopeErrors=0;bool centred=false;
 for(int file=1;file<argc;++file){std::string path=argv[file];auto source=std::make_unique<saturn>();std::ifstream machine(path+".render",std::ios::binary),input(path+".v2",std::ios::binary);machine.read(reinterpret_cast<char*>(source.get()),sizeof(*source));char magic[8];input.read(magic,8);input.read(reinterpret_cast<char*>(regs.data()),sizeof(regs));input.read(reinterpret_cast<char*>(v2ram.data()),sizeof(v2ram));input.read(reinterpret_cast<char*>(cram.data()),sizeof(cram));if(!machine||!input||std::memcmp(magic,"AV2SNAP1",8)||regs[786]!=352)return 2;
  auto saved=regs;unsigned display=regs[258]&1u;
  for(unsigned width:{512u,384u}){auto s=std::make_unique<saturn>(*source);s->cur=nullptr;s->fb_draw=display;Replay replay(s.get(),width,regs[788]!=0);saturn_vdp1_gpu_sink sink{&replay,Replay::draw,nullptr};vdp1_gpu_bind(s.get(),&sink);vdp1_execute(s.get());vdp1_gpu_bind(s.get(),nullptr);regs=saved;regs[256]=width;regs[784]=(width-352)/2;scanout.width=width;scanout.pixels.resize(width*224);std::vector<uint> before(width*224),after(width*224);
   for(unsigned mode=0;mode<2;++mode){regs[790]=regs[791]=mode&&alpha_intro_kanji_scene(s.get(),width,regs[788]!=0);for(unsigned bank=0;bank<2;++bank)for(unsigned at=0;at<131072;++at){auto& c=replay.image[mode?2:0];auto& m=replay.image[mode?3:1];unsigned byte=bank*VDP1_FB_SZ+at*2;fb[bank*131072+at]=(uint(c[byte])<<8)|c[byte+1];meshfb[bank*131072+at]=(uint(m[byte])<<8)|m[byte+1];}for(unsigned y=0;y<224;++y)for(unsigned x=0;x<width;++x){rotation_bank=0;hlsl_compose(uint3(x,y,0));(mode?after:before)[y*width+x]=argb(scanout.pixels[y*width+x].rgb);}}
   uint64_t changed=0;int left=9999,top=9999,right=-1,bottom=-1;for(unsigned y=0;y<224;++y)for(unsigned x=0;x<width;++x){uint a=after[y*width+x],r=(a>>16)&255u,g=(a>>8)&255u,b=a&255u;if(r>8&&r>g*3/2&&r>b*3/2){left=std::min(left,int(x));right=std::max(right,int(x));top=std::min(top,int(y));bottom=std::max(bottom,int(y));}changed+=before[y*width+x]!=after[y*width+x];}if(width==384)normalErrors+=changed;changedPixels+=changed;
   bool target=path.find("1800")!=std::string::npos;if(target&&width==512){centred=left+right+1==512&&top+bottom+1==224;ppm(path+".centred-before.ppm",before,width);ppm(path+".centred-after.ppm",after,width);std::ofstream capture(path+".kanji-shader-input",std::ios::binary);capture.write("ANATSN01",8);std::array<uint,4> h{width,224,0,0};capture.write(reinterpret_cast<const char*>(h.data()),sizeof(h));for(auto bytes:{std::pair<const void*,std::size_t>{regs.data(),sizeof(regs)},{v2ram.data(),sizeof(v2ram)},{cram.data(),sizeof(cram)},{fb.data(),sizeof(fb)},{meshfb.data(),sizeof(meshfb)},{after.data(),after.size()*4}})capture.write(static_cast<const char*>(bytes.first),bytes.second);}
   if((source->vdp2_reg[0x80/2]!=0x210u||source->vdp2_reg[0x84/2]!=0x310u)&&replay.moved)++scopeErrors;
   std::fprintf(stderr,"INTRO_ALIGNMENT field=%s width=%u moved=%u changed=%llu red_bounds=%d,%d,%d,%d\n",path.c_str(),width,replay.moved,(unsigned long long)changed,left,top,right+1,bottom+1);++cases;
  }
 }
 bool passed=centred&&!normalErrors&&!scopeErrors;std::printf("{\"passed\":%s,\"format_cases\":%u,\"normal_pixel_changes\":%llu,\"wide_changed_pixels\":%llu,\"unrelated_shot_changes\":%llu,\"target_symbol_centred\":%s,\"windows_gpu_execution\":false,\"scope\":\"Original command replay and independent source raster; complete Kanji group moved left20/down18 only in wide blue-burst intro shot\"}\n",passed?"true":"false",cases,(unsigned long long)normalErrors,(unsigned long long)changedPixels,(unsigned long long)scopeErrors,centred?"true":"false");return passed?0:1;
}
