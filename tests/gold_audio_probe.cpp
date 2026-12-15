// Development-only diagnosis of original Gold sound initialization/requests.
#include "../src/native_game.h"
#include <iostream>
int main(int argc,char **argv)try{
    if(argc!=2)return 2;
    auto assets=std::make_shared<alpha::Assets>(argv[1]);
    for(unsigned ticks:{120u,600u})for(unsigned variant=0;variant<3;++variant){
        alpha::NativeGame g(assets);g.machine().drawing=false;
        uint64_t gameEnergy=0;for(unsigned i=0;i<ticks;++i){auto o=g.step({});for(auto x:o.audio)gameEnergy+=int64_t(x)*x;}
        auto &m=g.machine();
        std::cout<<"BOOT "<<ticks<<" variant="<<variant<<" pc="<<std::hex<<m.soundCpu.pc<<" c00f="<<unsigned(m.soundRam[15])<<" cffd="<<unsigned(m.soundRam[0xffd])<<" cfff="<<unsigned(m.soundRam[0xfff])<<std::dec<<" energy="<<gameEnergy<<std::endl;
        std::vector<std::array<uint8_t,16>> queue;
        auto request=[&](unsigned id){std::array<uint8_t,16> r{};r[0]=id>>8;r[1]=id;r[2]=0xff;queue.push_back(r);};
        if(variant>=1)request(0xff00);
        if(variant>=2){request(0xff07);queue.back()[3]=queue.back()[4]=0xff;}
        request(1);unsigned sent=0;uint64_t energy=0;
        for(unsigned i=0;i<240;++i){if(sent<queue.size()&&m.LeaveSoundRequest(queue[sent].data()))++sent;m.RunAudioFrame();for(auto x:m.audio)energy+=int64_t(x)*x;m.audio.clear();}
        std::cout<<"END sent="<<sent<<"/"<<queue.size()<<" energy="<<energy<<" pc="<<std::hex<<m.soundCpu.pc<<" c00f="<<unsigned(m.soundRam[15])<<" cffd="<<unsigned(m.soundRam[0xffd])<<" cfff="<<unsigned(m.soundRam[0xfff])<<std::dec<<std::endl;
    }
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
