#include "../src/native_game.h"
#include "../src/hyper_max_results.h"
#include <sodium.h>
#include <algorithm>
#include <iostream>

int main(int argc,char **argv) try {
    if(argc!=2||sodium_init()<0)return 2;
    auto assets=std::make_shared<alpha::Assets>(argv[1]);
    if(!assets->hyperMax)throw std::runtime_error("HYPER MAX assets required");
    alpha::NativeGame game(assets);auto& m=game.machine();unsigned checked=0;
    for(unsigned id:{0u,1u,23u,36u,37u,38u,39u,45u,46u})
    for(unsigned side=0;side<2;++side)for(unsigned plane=0;plane<3;++plane)
    for(unsigned count:{17u,99u}) {
        std::fill(m.ram.begin()+0x421c,m.ram.begin()+0x430c,17);
        const uint32_t actor=side?0xff8800:0xff8400;
        m.Write8(actor+0x117,id);m.Write8(actor+0x100,side);
        const unsigned mapped=m.Read8((0x793480+id)^1);
        const uint32_t cell=(0xff421c+80*plane+40*side+alpha::hyper_max_results::recordId(mapped))^1;
        m.Write8(cell,count);
        const auto before=m.ram;
        m.cpu.a[5]=0xff8000;m.cpu.a[2]=actor;m.cpu.a[3]=0xff421c+80*plane;
        m.cpu.a[7]=0xff7ff0;
        m.cpu.CallGuest(0x185c2);
        for(unsigned at=0x421c;at<0x430c;++at) {
            const unsigned expected=at==(cell&0xffff)?std::min(count+1,99u):before[at];
            if(m.ram[at]!=expected)throw std::runtime_error("VS result counter altered an adjacent record");
        }
        if(m.cpu.interpreted)throw std::runtime_error("Result counter used interpreter");
        ++checked;
    }
    // A saved result must restore its current counters after another result.
    const auto saved=game.save();const auto counters=m.ram;
    std::fill(m.ram.begin()+0x421c,m.ram.begin()+0x430c,0);
    game.load(saved);
    const auto& restored=game.machine().ram;
    if(!std::equal(restored.begin()+0x421c,restored.begin()+0x430c,counters.begin()+0x421c))
        throw std::runtime_error("VS result counters became stale after load");
    std::cout<<"HYPER_MAX_RESULT_COUNTERS_PASS cases="<<checked<<" native=0 stale_load=0 adjacent_writes=0\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
