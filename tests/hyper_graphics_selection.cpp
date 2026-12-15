// Original HYPER UI observation, with test-only host-audio exclusion.
#include "hyper_graphics_ack.h"
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <sodium.h>
int main(int argc,char**argv)try{
    if((argc!=4&&argc!=5)||sodium_init()<0)return 2;
    auto assets=std::make_shared<alpha::Assets>(argv[1]);alpha::NativeGame game(assets);hyperGraphicsAudioAck(game);
    std::map<unsigned,rhk::net::Pads> script;std::ifstream input(argv[2]);std::string line;
    while(std::getline(input,line)){std::istringstream row(line);unsigned f;uint64_t a,b;if(row>>f>>std::hex>>a>>b)script[f]={a,b};}
    const auto out=std::filesystem::path(argv[3]);std::filesystem::create_directories(out);rhk::net::Pads pads{};
    const unsigned fields=argc==5?std::stoul(argv[4]):900;
    for(unsigned f=0;f<fields;++f){
        if(auto it=script.find(f);it!=script.end())pads=it->second;game.step(pads);
        if(f%30==0){
            auto&m=game.machine();std::cout<<"HYPER_ORIGINAL_UI field="<<f<<" mode="<<m.Read16(0xff8000)<<","<<m.Read16(0xff8004)<<","<<m.Read16(0xff8008)<<","<<m.Read16(0xff800c)<<" chars="<<unsigned(m.Read8(0xff8503))<<","<<unsigned(m.Read8(0xff8903))<<" stage="<<m.Read16(0xff8100)/2<<" stage_cursor="<<m.Read16(0xff4314)/2<<" native_audio_mixing_excluded=1\n";
            std::ofstream pic(out/(std::to_string(f)+".ppm"),std::ios::binary);pic<<"P6\n384 224\n255\n";
            for(unsigned i=0;i<384*224;++i){auto c=m.Picture()[i];char b[]={char(c),char(c>>8),char(c>>16)};pic.write(b,3);}
        }
    }
    if(game.machine().cpu.interpreted)throw std::runtime_error("Interpreter used");return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
