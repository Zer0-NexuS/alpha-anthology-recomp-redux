#define ALPHA_COMPOSITION_LIBRARY
#include "saturn_composition_shader.cpp"
int main(int argc,char **argv){
 for(int i=1;i<argc;++i){const std::string path=argv[i];std::ifstream in(path,std::ios::binary);char magic[8];in.read(magic,8);if(std::memcmp(magic,"ANATRF01",8))return 2;
  for(auto bytes:{std::pair<void*,std::size_t>{regs.data(),sizeof(regs)},{v2ram.data(),sizeof(v2ram)},{cram.data(),sizeof(cram)},{fb.data(),sizeof(fb)},{meshfb.data(),sizeof(meshfb)}})in.read(static_cast<char*>(bytes.first),bytes.second);if(!in)return 2;
  const unsigned width=regs[256],height=regs[257];scanout.width=width;scanout.pixels.resize(width*height);std::vector<uint> pixels(width*height);
  std::ofstream out(path+".ppm",std::ios::binary);out<<"P6\n"<<width<<' '<<height<<"\n255\n";
  for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x){rotation_bank=0;hlsl_compose(uint3(x,y,0));uint c=pixels[y*width+x]=argb(scanout.pixels[y*width+x].rgb);char rgb[]{char(c>>16),char(c>>8),char(c)};out.write(rgb,3);}
  std::ofstream proof(path+".shader-input",std::ios::binary);proof.write("ANATSN01",8);std::array<uint,4> header{width,height,0,0};proof.write(reinterpret_cast<const char*>(header.data()),sizeof(header));for(auto bytes:{std::pair<const void*,std::size_t>{regs.data(),sizeof(regs)},{v2ram.data(),sizeof(v2ram)},{cram.data(),sizeof(cram)},{fb.data(),sizeof(fb)},{meshfb.data(),sizeof(meshfb)},{pixels.data(),pixels.size()*4}})proof.write(static_cast<const char*>(bytes.first),bytes.second);
  if(!out||!proof)return 2;std::printf("LIVE_COMMAND_REFERENCE field=%u width=%u Windows_GPU=false\n",regs[793],width);
 }
}
