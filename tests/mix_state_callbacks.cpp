#include "../src/native_game.h"
#include "../third_party/cps2recomp/runtime/native.h"
#include <sodium.h>
#include <algorithm>
#include <iostream>

int main(int argc,char **argv) try {
    if(argc!=2||sodium_init()<0)return 2;
    auto assets=std::make_shared<alpha::Assets>(argv[1]);
    alpha::NativeGame game(assets);auto &m=game.machine();
    if(!assets->mix)throw std::runtime_error("MIX callback test needs the current MIX files");
    const auto &code=*m.cpu.nativeCode;
    unsigned missing=0;
    for(unsigned n=0;n<5;++n){
        const uint32_t target=0x3b528+int16_t(m.Read16(0x3b528+2*n));
        const auto *entry=std::lower_bound(code.entries,code.entries+code.entryCount,target,
            [](const auto &row,uint32_t at){return row.address<at;});
        const bool found=entry!=code.entries+code.entryCount&&entry->address==target;
        std::cout<<"MIX_CALLBACK "<<std::hex<<target<<" compiled="<<found<<'\n';
        missing+=!found;
    }
    if(missing)throw std::runtime_error("Reachable original MIX state callbacks are missing");
    for(uint32_t pc:{0x3b5bau,0x3b5e8u}){
        const auto *entry=std::lower_bound(code.entries,code.entries+code.entryCount,pc,
            [](const auto &row,uint32_t at){return row.address<at;});
        m.cpu.a[6]=0xff8400;m.cpu.pc=pc;m.cpu.cycles=0;m.cpu.budget=100000;
        m.Write8(0xff8433,0x80);m.Write8(0xff840b,0);
        entry->fn(m.cpu);
        if(m.cpu.pc!=0x30c6c||m.cpu.interpreted)throw std::runtime_error("Native MIX callback result differs");
        if(m.Read8(0xff840b)!=(pc==0x3b5e8))throw std::runtime_error("Native MIX callback facing differs");
        std::cout<<"MIX_CALLBACK_EXECUTED "<<std::hex<<pc<<" next="<<m.cpu.pc<<" native=true\n";
    }
    std::cout<<"MIX_STATE_CALLBACKS_PASS table=5 executed=2 interpreted=0\n";
}catch(const std::exception &error){std::cerr<<error.what()<<'\n';return 1;}
