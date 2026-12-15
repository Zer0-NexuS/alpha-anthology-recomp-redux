// Independently generated source vectors versus actual static original tasks.
// Bounded component memory only; no production title/runtime acceptance.
#include "original_alpha3_menu.h"
#include <array>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>
using alpha::native_options::Context;
namespace source=alpha::native_options::alpha3;
static void need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
static std::vector<uint8_t> file(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);need(bool(f),"Missing independent Alpha3 vectors");return {std::istreambuf_iterator<char>(f),{}};}
struct Memory {
    std::array<uint8_t,0x10000> native;
    std::array<uint8_t,0x3000> saved;
    std::array<uint8_t,0x4000> scratch;
    std::array<uint8_t,0x1000> stack;
    Context c;
    static constexpr uint32_t nativeBase=0x1008000,savedBase=0x2000000,stackBase=0x3000000;
    uint8_t& byte(uint32_t at){
        if(at>=0x1000000&&at<0x1010000)return native[at-0x1000000];
        if(at>=savedBase&&at<savedBase+saved.size())return saved[at-savedBase];
        if(at>=0x70000000&&at<0x70004000)return scratch[at-0x70000000];
        if(at>=stackBase&&at<stackBase+stack.size())return stack[at-stackBase];
        throw std::runtime_error("Alpha3 original data escaped bounded memory");
    }
    Memory(){reset();c.read=[&](uint32_t at,unsigned n){
        if(at==0x19e438&&n==4)return uint64_t(savedBase);
        if(at==0x70001114&&n==4)return uint64_t(nativeBase);
        uint64_t v=0;for(unsigned i=0;i<n;++i)v|=uint64_t(byte(at+i))<<(8*i);return v;
    };c.write=[&](uint32_t at,uint64_t v,unsigned n){for(unsigned i=0;i<n;++i)byte(at+i)=v>>(8*i);};}
    void reset(){native.fill(0xa5);saved.fill(0x5a);scratch.fill(0);stack.fill(0);c.registers={};c.put(29,stackBase+0x800);}
    void run(uint32_t start,uint32_t stop,bool copies=false){
        c.pc=start;
        for(unsigned step=0;step<16384;++step){
            if(c.pc==stop)return;
            if(copies&&c.pc==0x118a60){
                const auto dst=uint32_t(c.get(4)),src=uint32_t(c.get(5)),n=uint32_t(c.get(6));
                need((dst==nativeBase-0x3e8e&&src==savedBase+0x34c&&n==8)
                    ||(dst==nativeBase-0x3e5b&&src==savedBase+0x346&&n==3),"Alpha3 original flag copy arguments differ");
                for(unsigned i=0;i<n;++i)byte(dst+i)=byte(src+i);
                c.put(2,dst);c.pc=c.get(31);continue;
            }
            if(!source::dispatch(c))throw std::runtime_error("Alpha3 data left the original compiled source at "+std::to_string(c.pc));
        }
        throw std::runtime_error("Alpha3 original data source did not terminate");
    }
};
int main(int argc,char** argv)try{
    if(argc!=2)return 2;const std::filesystem::path root=argv[1];Memory m;
    auto vectors=file(root/"cache/tests/alpha3_scalar_vectors181.bin");
    need(vectors.size()==12+14400*17&&std::string(vectors.begin(),vectors.begin()+8)=="A3NSCL01","Invalid scalar vectors");
    constexpr unsigned offsets[]={0x80a0,0x80a1,0x80a2,0x80a3,0x80de,0x80df,0x80a4,0x80bb,0x8098};
    for(unsigned row=0;row<14400;++row){
        m.reset();const auto* v=vectors.data()+12+row*17;std::copy_n(v,8,m.saved.begin()+0x33c);
        auto expected=m.native;for(unsigned i=0;i<9;++i)expected[offsets[i]]=v[8+i];
        m.run(0x5799bc,0x579a8c);need(m.native==expected,"Alpha3 scalar source vector or unrelated RAM differs");
    }
    std::cout<<"ALPHA3_ORIGINAL_SCALARS_PASS cases=14400\n"<<std::flush;
    // The17 Extra readers belong to the game, beyond this native-menu task's
    // compilation graph. Their4352 independent MIPS vectors are verified by
    // audit_alpha3_options181.py; compare the compiled game/CCR path separately.
    for(unsigned seed=0;seed<1024;++seed){
        m.reset();for(unsigned i=0;i<8;++i)m.saved[0x34c+i]=uint8_t(seed*53+i*37);
        for(unsigned i=0;i<3;++i)m.saved[0x346+i]=uint8_t(seed*17+i*29);
        auto expected=m.native;std::copy_n(m.saved.begin()+0x34c,8,expected.begin()+0x4172);
        std::copy_n(m.saved.begin()+0x346,3,expected.begin()+0x41a5);const auto saved=m.saved;
        m.run(0x579a8c,0x579adc,true);need(m.native==expected&&m.saved==saved,"Alpha3 Secret/Extra original copy differs");
        expected[0x80bb]=(m.saved[0x350]&128)?0:1;m.run(0x579adc,0x579b14);
        need(m.native==expected&&m.saved==saved,"Alpha3 native derived secondary rule differs");
    }
    for(unsigned seed=0;seed<64;++seed)for(unsigned clear=0;clear<2;++clear){
        m.reset();for(unsigned i=0;i<2784;++i)m.saved[0x36c+i]=uint8_t(seed*53+i*37);
        m.native[0x80e9]=clear;const auto before=m.native;auto expected=m.native;
        std::copy_n(m.saved.begin()+0x36c,2784,expected.begin()+0x23c4);
        for(unsigned row=0;row<174;++row){expected[0x23c4+row*16+12]=clear?0:before[0x23c4+row*16+12];expected[0x23c4+row*16+15]=row/29;}
        const auto saved=m.saved;m.run(0x579b2c,0x579d98);
        need(m.native==expected&&m.saved==saved,"Alpha3 original record import or mark/class normalization differs");
        m.saved.fill(0x96);auto expectedSaved=m.saved;std::copy_n(m.native.begin()+0x23c4,2784,expectedSaved.begin()+0x36c);
        for(unsigned row=0;row<174;++row){expectedSaved[0x36c+row*16+12]=0;expectedSaved[0x36c+row*16+15]=row/29;}
        const auto native=m.native;m.run(0x57a2ac,0x57a3cc);
        need(m.saved==expectedSaved&&m.native==native,"Alpha3 original record export or unrelated bytes differ");
    }
    std::cout<<"ALPHA3_ORIGINAL_DATA_PASS scalar_vectors=14400 flag_copies_and_secondary=1024 record_imports=128 record_exports=128 record_bytes=2784 native_marks_preserved_or_cleared=true original_class_normalization=true unrelated_bytes_unchanged=true static_source=true compiled_game_flags_pending=true title_entry=false\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
