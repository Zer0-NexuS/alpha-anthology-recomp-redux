// Development-only inventory of the actual native Gold renderer's objects.
#include "../src/native_game.h"
#include "../src/state_with_frame.h"
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <tuple>
#include <sodium.h>
int main(int argc,char **argv)try{
    if(argc!=4)return 2;if(sodium_init()<0)return 3;
    auto assets=std::make_shared<alpha::Assets>(argv[1]);alpha::NativeGame game(assets);
    std::map<unsigned,rhk::net::Pads> inputs;std::ifstream script(argv[2]);std::string line;
    while(std::getline(script,line)){if(line.empty()||line[0]=='#')continue;std::istringstream row(line);unsigned n,p1,p2;if(row>>n>>std::hex>>p1>>p2)inputs[n]={p1,p2};}
    rhk::net::Pads pads{};
    const bool savedInput=std::filesystem::path(argv[2]).extension()==".state";
    if(savedInput){std::ifstream f(argv[2],std::ios::binary);std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)),{});game.load(alpha::DecodeStateWithFrame(bytes).state);}
    for(unsigned n=0;!savedInput&&n<=2400;++n){if(auto p=inputs.find(n);p!=inputs.end())pads=p->second;game.step(pads);
        if(n%300==0){auto &m=game.machine();std::cout<<"STATE "<<n<<" mode="<<m.Read16(0xFF8000)<<","<<m.Read16(0xFF8004)<<","<<m.Read16(0xFF8008)<<","<<m.Read16(0xFF800C)
            <<" stage="<<m.Read16(0xFF8100)/2<<" camera="<<m.Read16(0xFF82A2)<<" ends="<<m.Read16(0xFF82C4)<<","<<m.Read16(0xFF82C6)
            <<" computer="<<unsigned(m.Read8(0xFF84A4))<<","<<unsigned(m.Read8(0xFF88A4))<<std::endl;}
    }
    auto bytes=game.save();std::ofstream save(std::string(argv[3])+".state",std::ios::binary);save.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
    auto &m=game.machine();std::set<std::tuple<uint32_t,uint16_t,int,int>> seen;
    m.video.placeObject=[&](uint32_t tile,uint16_t attr,int &x,int &y){
        const int px=((x+((attr&0x80)?m.objectRegs[4]:0)+64-m.objectRegs[4])&0x3FF)-64;
        const int py=((y+((attr&0x80)?m.objectRegs[5]:0)+16-m.objectRegs[5])&0x3FF)-16;
        seen.emplace(tile,attr,px,py);return true;};
    std::array<uint32_t,384*224> picture;
    for(unsigned y=0;y<224;++y)m.video.RenderLine(y,picture.data()+384*y);m.video.placeObject={};
    for(auto [tile,attr,x,y]:seen)std::cout<<"OBJECT "<<std::hex<<tile<<" "<<attr<<std::dec<<" "<<x<<" "<<y<<'\n';
    std::ofstream ppm(std::string(argv[3])+".ppm",std::ios::binary);ppm<<"P6\n384 224\n255\n";
    for(auto c:picture){char rgb[]={char(c),char(c>>8),char(c>>16)};ppm.write(rgb,3);}
    if(m.cpu.interpreted||m.soundCpu.interpreted)return 4;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
