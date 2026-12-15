// Execute verified original static C++ units against bounded memory callbacks.
// This is a component data-contract test, not native title entry or audio proof.
#include "original_alpha_menu.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <stdexcept>

using alpha::native_options::Context;
namespace source=alpha::native_options::alpha1;
static void need(bool ok,const char *why){if(!ok)throw std::runtime_error(why);}
struct Memory {
    std::array<uint8_t,0x10000> native;
    std::array<uint8_t,0x3000> saved;
    Context context;
    static constexpr uint32_t nativeBase=0x1008000,savedBase=0x2000000;
    uint8_t& byte(uint32_t at) {
        if(at>=0x1000000&&at<0x1010000)return native[at-0x1000000];
        if(at>=savedBase&&at<savedBase+saved.size())return saved[at-savedBase];
        throw std::runtime_error("Original data contract escaped bounded memory");
    }
    Memory(){reset();context.read=[&](uint32_t at,unsigned n){
        if(at==0x19e438&&n==4)return uint64_t(savedBase);
        if(at==0x70001114&&n==4)return uint64_t(nativeBase);
        uint64_t out=0;for(unsigned i=0;i<n;++i)out|=uint64_t(byte(at+i))<<(i*8);return out;
    };context.write=[&](uint32_t at,uint64_t value,unsigned n){for(unsigned i=0;i<n;++i)byte(at+i)=value>>(i*8);};}
    void reset(){native.fill(0xa5);saved.fill(0x5a);}
    void run(uint32_t start,uint32_t stop,bool soundBoundary=false,bool copyBoundary=false) {
        context.pc=start;
        for(unsigned step=0;step<2048;++step) {
            if(context.pc==stop)return;
            if(soundBoundary&&context.pc==0x14b3e0){context.pc=context.get(31);continue;}
            if(copyBoundary&&context.pc==0x118a60){
                const auto dst=uint32_t(context.get(4)),src=uint32_t(context.get(5)),size=uint32_t(context.get(6));
                need((dst==nativeBase-0x36ce&&src==savedBase+0x16c&&size==8)
                     ||(dst==nativeBase-0x36ae&&src==savedBase+0x166&&size==3),"Original Secret/Extra copy arguments differ");
                for(unsigned i=0;i<size;++i)byte(dst+i)=byte(src+i);
                context.put(2,dst);context.pc=context.get(31);continue;
            }
            bool found=false;
            if(context.pc>=0x3d3c30&&context.pc<0x3d4430)found=source::unit0(context);
            else if(context.pc>=0x3d4430&&context.pc<0x3d4c30)found=source::unit1(context);
            else if(context.pc>=0x3d8c30&&context.pc<0x3d9390)found=source::unit10(context);
            need(found,"Original data contract left the compiled source units");
        }
        throw std::runtime_error("Original data contract did not terminate");
    }
};
int main()try{
    Memory m;unsigned scalarCases=0,uiCases=0;
    constexpr std::array<unsigned,6> maximum{7,3,4,3,2,1};
    constexpr std::array<unsigned,6> nativeOffsets{0x81a0,0x81a1,0x81a2,0x81a3,0x81a4,0x81bb};
    // All valid six-selector combinations and both original BGM choices.
    for(unsigned ordinal=0;ordinal<3840;++ordinal)for(unsigned bgm=0;bgm<2;++bgm){
        m.reset();unsigned value=ordinal;
        std::array<uint8_t,6> selected{};
        for(unsigned i=0;i<selected.size();++i){selected[i]=value%(maximum[i]+1);value/=maximum[i]+1;m.saved[0x15c+i]=selected[i];}
        need(value==0,"Scalar enumeration exceeds the original limits");m.saved[0x164]=bgm;
        auto expected=m.native;
        for(unsigned i=0;i<selected.size();++i)expected[nativeOffsets[i]]=selected[i]+(i==4);
        expected[0x81ce]=bgm;expected[0x8198]=1;
        m.run(0x3d9004,0x3d90d0);
        need(m.native==expected,"Original scalar/BGM import differs or writes unrelated RAM");++scalarCases;
    }
    constexpr std::array<uint32_t,8> routes{0x3d43b4,0x3d4420,0x3d448c,0x3d453c,0x3d45ec,0x3d461c,0x3d46cc,0x3d46fc};
    constexpr std::array<unsigned,8> offsets{0x15c,0x15d,0x15e,0x15f,0x161,0x160,0x162,0x163};
    constexpr std::array<unsigned,8> limits{7,3,4,3,1,2,1,1};
    for(unsigned row=0;row<routes.size();++row)for(unsigned value=0;value<=limits[row];++value)for(unsigned pulse=0;pulse<4;++pulse){
        m.reset();m.saved[offsets[row]]=value;const auto before=m.saved;
        m.context.put(16,pulse);m.run(routes[row],0x3d4850,true);
        const bool toggle=row==4||row>=6;
        const unsigned expected=toggle?(value^unsigned(pulse!=0)):(value+limits[row]+1+unsigned((pulse&1)!=0)-unsigned((pulse&2)!=0))%(limits[row]+1);
        auto image=before;image[offsets[row]]=expected;
        need(m.saved==image,"Original UI selector limit, wrap or unrelated save byte differs");++uiCases;
    }
    for(unsigned seed=0;seed<1024;++seed){
        m.reset();
        for(unsigned i=0;i<8;++i)m.saved[0x16c+i]=uint8_t(seed*53+i*37);
        for(unsigned i=0;i<3;++i)m.saved[0x166+i]=uint8_t(seed*17+i*29);
        auto expected=m.native;std::copy_n(m.saved.begin()+0x16c,8,expected.begin()+0x4932);
        std::copy_n(m.saved.begin()+0x166,3,expected.begin()+0x4952);
        const auto before=m.saved;m.run(0x3d90d0,0x3d9118,false,true);
        need(m.native==expected&&m.saved==before,"Original complete Secret/Extra byte copy differs");
    }
    // Original records are two adjacent 80-byte groups, with no extra tail.
    for(unsigned seed=0;seed<64;++seed){
        m.reset();std::array<uint8_t,160> records;
        for(unsigned i=0;i<records.size();++i)records[i]=(seed*53+i*37)&255;
        std::copy(records.begin(),records.end(),m.saved.begin()+0x18c);
        auto expected=m.native;std::copy(records.begin(),records.end(),expected.begin()+0xaea0);
        const auto saved=m.saved;m.run(0x3d9130,0x3d91bc);
        need(m.native==expected&&m.saved==saved,"Original 160-byte record import differs");
        m.saved.fill(0x96);auto expectedSaved=m.saved;std::copy(records.begin(),records.end(),expectedSaved.begin()+0x18c);
        const auto native=m.native;m.run(0x3d92e0,0x3d936c);
        need(m.saved==expectedSaved&&m.native==native,"Original 160-byte record export differs");
    }
    std::cout<<"ALPHA_ORIGINAL_DATA scalar_cases="<<scalarCases<<" bgm_choices=2 ui_cases="<<uiCases<<" damage_maximum=3 secret_extra_copies=1024 opaque_extra_bits_preserved=true record_imports=64 record_exports=64 record_bytes=160 unrelated_bytes_unchanged=true source_static_units=true title_entry=false actual_music=false\n";
    return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
