// Compose captured, ordered native GPU framebuffer resources. No reconstructed
// guest machine or missing external HUD-tag context is involved.
#define ALPHA_COMPOSITION_LIBRARY
#include "saturn_composition_shader.cpp"
#include <string>
int main(int argc,char**argv){
 for(int n=1;n<argc;++n){std::string path=argv[n];std::ifstream in(path,std::ios::binary);char magic[8];in.read(magic,8);
  if(std::memcmp(magic,"ANATRF01",8))return 2;
  for(auto p:{std::pair<void*,std::size_t>{regs.data(),sizeof(regs)},{v2ram.data(),sizeof(v2ram)},{cram.data(),sizeof(cram)},{fb.data(),sizeof(fb)},{meshfb.data(),sizeof(meshfb)}})in.read(static_cast<char*>(p.first),p.second);
  if(!in)return 3;unsigned w=regs[256],h=regs[257];if((w!=512&&w!=384)||h!=224)return 4;
  scanout.width=w;scanout.pixels.resize(w*h);
  std::ofstream out(path+".png.ppm",std::ios::binary),proof(path+".shader-input",std::ios::binary);out<<"P6\n"<<w<<' '<<h<<"\n255\n";
  proof.write("ANATSN01",8);std::array<uint,4> header{w,h,0,0};proof.write(reinterpret_cast<const char*>(header.data()),sizeof(header));
  for(auto p:{std::pair<const void*,std::size_t>{regs.data(),sizeof(regs)},{v2ram.data(),sizeof(v2ram)},{cram.data(),sizeof(cram)},{fb.data(),sizeof(fb)},{meshfb.data(),sizeof(meshfb)}})proof.write(static_cast<const char*>(p.first),p.second);
  for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){rotation_bank=0;hlsl_compose(uint3(x,y,0));uint c=argb(scanout.pixels[y*w+x].rgb);char b[]{char(c>>16),char(c>>8),char(c)};out.write(b,3);proof.write(reinterpret_cast<const char*>(&c),4);}
  if(!out||!proof)return 5;
 }
}
