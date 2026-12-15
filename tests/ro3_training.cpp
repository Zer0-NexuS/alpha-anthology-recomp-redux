#include "../src/native_game.h"
#include <fstream>
#include <iostream>
#include <sstream>
int main(int argc,char **argv)try{
    if(argc!=4)return 2;auto assets=std::make_shared<alpha::Assets>(argv[1]);alpha::NativeGame game(assets),reference(assets);reference.machine().cpuMode=cps2recomp::M68K::Mode::Blocks;reference.machine().soundMode=cps2recomp::Z80::Mode::Blocks;
    auto options=game.options();options.values[2]=3;game.options(options);reference.options(options);
    std::map<unsigned,rhk::net::Pads> inputs;std::ifstream script(argv[2]);std::string line;
    while(std::getline(script,line)){if(line.empty()||line[0]=='#')continue;std::istringstream row(line);unsigned n;uint64_t a,b;if(row>>n>>std::hex>>a>>b)inputs[n]={a,b};}
    rhk::net::Pads pads;unsigned trainingTicks=0;
    for(unsigned n=0;n<3000;++n){if(auto i=inputs.find(n);i!=inputs.end())pads=i->second;auto a=game.step(pads),b=reference.step(pads);auto &m=game.machine();
        if(game.save()!=reference.save()||a.audio!=b.audio||!std::equal(m.Picture(),m.Picture()+384*224,reference.machine().Picture()))throw std::runtime_error("Native/reference training mismatch at tick "+std::to_string(n));
        if(n%300==0)std::cout<<"tick="<<n<<" states="<<m.Read16(0xFF8000)<<","<<m.Read16(0xFF8004)<<","<<m.Read16(0xFF8008)<<" cursor="<<unsigned(m.Read8(0xFF4001))<<" timer="<<unsigned(m.Read8(0xFF80A3))<<" clock="<<unsigned(m.Read8(0xFF8108))<<std::endl;
        if(n>1200&&m.Read16(0xFF8000)==2&&m.Read16(0xFF8004)==4&&m.Read16(0xFF8008)==6){if(m.Read8(0xFF80A3)!=4||game.options().values[2]!=3)throw std::runtime_error("Native settings overwrote training timer");++trainingTicks;}
    }
    if(trainingTicks<100)throw std::runtime_error("Training fight was not reached");
    auto &m=game.machine();std::ofstream out(argv[3],std::ios::binary);out<<"P6\n384 224\n255\n";for(unsigned i=0;i<384*224;++i){auto c=m.Picture()[i];char rgb[]={char(c),char(c>>8),char(c>>16)};out.write(rgb,3);}
    std::cout<<"Training native/reference: 3000/3000 states, pictures and audio outputs matched.\n";
    std::cout<<"Training forced infinity preserved for "<<trainingTicks<<" fight ticks; requested fast-timer setting retained for later modes; interpreters="<<m.cpu.interpreted<<","<<m.soundCpu.interpreted<<"\n";
    return m.cpu.interpreted||m.soundCpu.interpreted?4:0;
}catch(const std::exception&e){std::cerr<<e.what()<<"\n";return 3;}
