#pragma once
// Private original-service observation. This is never linked into a player.
#include "dream/runtime/mem/dc_memory.h"
#include "dream/runtime/sh4/ctx.h"
#include <array>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <exception>
#include <fstream>
#include <map>
#include <set>
#include <vector>

namespace alpha::naomi {
inline void observe_service_read(std::uint32_t address,unsigned bytes,std::uint32_t value){
    static const char* path=std::getenv("ALPHA_NAOMI_SERVICE_READS");if(!path)return;
    const auto physical=address&0x1fffffffu;
    if(physical<0x0c018000u||physical+bytes>0x0c01f200u)return;
    static std::set<std::uint64_t> seen;
    if(!seen.insert((std::uint64_t(physical)<<3)|bytes).second)return;
    std::ofstream file(path,std::ios::app);file<<'['<<physical<<','<<bytes<<','<<value<<"]\n";
    file.flush();if(!file)std::abort();
}
inline std::uint8_t service_read8(dream::Memory&m,std::uint32_t a){auto v=m.read8(a);observe_service_read(a,1,v);return v;}
inline std::uint16_t service_read16(dream::Memory&m,std::uint32_t a){auto v=m.read16(a);observe_service_read(a,2,v);return v;}
inline std::uint32_t service_read32(dream::Memory&m,std::uint32_t a){auto v=m.read32(a);observe_service_read(a,4,v);return v;}
class ServiceTrace {
    std::uint32_t address_;
    dream::sh4::Ctx& context_;
    dream::mem::DcMemory* memory_=nullptr;
    dream::sh4::Ctx before_{};
    std::vector<std::uint32_t> ram_;
    int exceptions_;
    const char* path_=nullptr;
public:
    ServiceTrace(std::uint32_t address,dream::sh4::Ctx& c,dream::Memory& m)
        :address_(address),context_(c),exceptions_(std::uncaught_exceptions()) {
        path_=std::getenv("ALPHA_NAOMI_SERVICE_TRACE");if(!path_)return;
        static std::map<std::uint32_t,std::set<std::array<std::uint32_t,4>>> seen;
        auto& keys=seen[address];std::array key{c.r[4],c.r[5],c.r[6],c.r[7]};
        if(keys.size()>=8||!keys.insert(key).second){path_=nullptr;return;}
        memory_=dynamic_cast<dream::mem::DcMemory*>(&m);if(!memory_)std::abort();
        before_=c;ram_.resize(memory_->ram_size()/4);
        std::memcpy(ram_.data(),memory_->ram(),memory_->ram_size());
    }
    ~ServiceTrace(){
        if(!path_)return;
        try{
            std::ofstream file(path_,std::ios::app);if(!file)std::abort();
            file<<"{\"service\":"<<address_<<",\"cycle_before\":"<<before_.cycles
                <<",\"cycles\":"<<context_.cycles-before_.cycles<<",\"returned\":"
                <<(std::uncaught_exceptions()==exceptions_?"true":"false")<<",\"arguments\":[";
            for(unsigned i=4;i<8;++i)file<<(i==4?"":",")<<before_.r[i];
            file<<"],\"r0_before\":"<<before_.r[0]<<",\"r0_after\":"<<context_.r[0]<<",\"registers_after\":[";
            for(unsigned i=0;i<16;++i)file<<(i?",":"")<<context_.r[i];
            file<<"],\"ram_word_changes\":[";unsigned changed=0;
            for(std::size_t i=0;i<ram_.size();++i){
                std::uint32_t value;std::memcpy(&value,memory_->ram()+i*4,4);
                if(value==ram_[i])continue;
                if(changed<4096)file<<(changed?",":"")<<'['<<(0x0c000000u+i*4)<<','<<ram_[i]<<','<<value<<']';
                ++changed;
            }
            file<<"],\"total_changed_words\":"<<changed<<",\"all_changes_recorded\":"<<(changed<=4096?"true":"false")<<"}\n";
            file.flush();if(!file)std::abort();
        }catch(...){std::abort();}
    }
};
}
