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
    const auto present=[&](uint32_t pc){
        const auto *entry=std::lower_bound(code.entries,code.entries+code.entryCount,pc,
            [](const auto &row,uint32_t at){return row.address<at;});
        return entry!=code.entries+code.entryCount&&entry->address==pc&&entry->fn;
    };
    unsigned vectorSlots=0;
    for(unsigned n=1;n<48;++n){
        const uint32_t pc=(uint32_t(m.Read16(4*n))<<16)|m.Read16(4*n+2);
        if(!pc)continue;
        if(!present(pc))throw std::runtime_error("Original MIX exception vector is missing");
        ++vectorSlots;
    }
    unsigned serviceSlots=0;
    for(auto [base,count]:{std::pair{0xf7cau,8u},std::pair{0xf7dau,9u},std::pair{0xf7ecu,11u}})
        for(unsigned n=0;n<count;++n){
            if(!present(base+int16_t(m.Read16(base+2*n))))throw std::runtime_error("Original MIX service callback is missing");
            ++serviceSlots;
        }
    std::cout<<"MIX_SERVICE_VECTOR_SLOTS_PASS service="<<serviceSlots<<" nonzero_vectors="<<vectorSlots<<'\n';
    constexpr std::pair<uint32_t,unsigned> absoluteTables[]{
        {0x125e2,8},{0x26864,9},{0x37f42,38},{0x3834e,121},
        {0x38572,36},{0x3863c,34},{0x386fc,5},{0x3874a,16},
        {0x387aa,2},{0x880c6,9},{0xb7932,6},
        {0xd23f6,32},{0xd2476,32},{0xd24f6,32},{0xd2576,32},{0xd25f6,32},
        {0xd2676,32},{0xd26f6,32},{0xd2776,32},{0xd27f6,32},{0xd29f6,32},
        {0xd2af6,32},{0xd2b76,32},{0xd2bf6,32},{0xd5476,32}};
    unsigned absoluteRows=0,reservedRows=0;
    for(auto [base,count]:absoluteTables)for(unsigned n=0;n<count;++n){
        const uint32_t target=(uint32_t(m.Read16(base+4*n))<<16)|m.Read16(base+4*n+2);
        if(target==0x0c){++reservedRows;continue;}
        const auto *entry=std::lower_bound(code.entries,code.entries+code.entryCount,target,
            [](const auto &row,uint32_t at){return row.address<at;});
        if(entry==code.entries+code.entryCount||entry->address!=target)
            throw std::runtime_error("Original MIX object/effect callback is missing");
        ++absoluteRows;
    }
    std::cout<<std::dec<<"MIX_ABSOLUTE_CALLBACKS_PASS tables="<<std::size(absoluteTables)<<" native_slots="<<absoluteRows<<" reserved_slots="<<reservedRows<<" reported_handler=07E3A8\n";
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
    return 0;
}catch(const std::exception &error){std::cerr<<error.what()<<'\n';return 1;}
