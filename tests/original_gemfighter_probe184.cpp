// Private compiled-original component checks. No title/player/GPU/PCM acceptance.
#include "native_options/original_gemfighter.h"
#include "original_gemfighter_menu.h"
#include <sodium.h>
#include <algorithm>
#include <array>
#include <climits>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace alpha::native_options;
static void need(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
static std::vector<uint8_t> read(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error(p.string());return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char**argv)try{
    if(argc!=3||sodium_init()<0)return 2;
    const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
    const auto dir=root/"cache/menu/native-options";
    const auto module=read(root/"cache/anthology/modules/X_0536.dec"),elf=read(dir/"system.elf"),resident=read(dir/"resident.module");
    const std::vector<uint8_t> factory(resident.begin()+0xd010,resident.begin()+0x10010);
    unsigned stores=0;
    for(unsigned alignment=0;alignment<4;alignment++)for(unsigned seed=0;seed<128;seed++){
        std::array<uint8_t,128> memory,expected;for(unsigned n=0;n<memory.size();n++)memory[n]=uint8_t(seed*37+n*19);expected=memory;
        const uint64_t value=0xfedcba9800000000ull|uint32_t(seed*0x13579bdu+0x87654321u);
        for(unsigned n=0;n<4;n++)expected[alignment+54+n]=uint8_t(value>>(n*8));
        Context c;c.pc=0x22569c;c.put(3,0x1000+alignment);c.put(4,value);
        c.read=[&](uint32_t at,unsigned count){need(at>=0x1000&&at+count<=0x1080,"Private source memory read escaped");uint64_t v=0;for(unsigned n=0;n<count;n++)v|=uint64_t(memory[at-0x1000+n])<<(8*n);return v;};
        c.write=[&](uint32_t at,uint64_t v,unsigned count){need(at>=0x1000&&at+count<=0x1080,"Private source memory write escaped");for(unsigned n=0;n<count;n++)memory[at-0x1000+n]=v>>(8*n);};
        for(unsigned n=0;c.pc!=0x2256a4;n++){need(n<8&&gemfighter::dispatch(c),"Compiled original unaligned pair escaped");}
        need(memory==expected&&c.get(3)==0x1000+alignment&&c.get(4)==value,"Original unaligned pair changed the wrong bytes/registers");stores++;
    }
    std::cout<<"GEM_ORIGINAL_UNALIGNED_PASS cases="<<stores<<" alignments=4 untouched_bytes_exact=true source_pair=22569C/2256A0\n"<<std::flush;
    unsigned divisions=0;
    for(int32_t value:{INT_MIN,-1024,-17,-4,-3,-2,-1,0,1,2,3,4,17,1024,INT_MAX}){
        Context c;c.pc=0x41b114;c.put(3,Context::sign32(uint32_t(value)));c.put(2,3);
        need(gemfighter::dispatch(c)&&c.pc==0x41b118,"Original DIV did not stop at its own source boundary");
        need(c.multiplyLow==Context::sign32(uint32_t(int64_t(value)/3))&&c.multiplyHigh==Context::sign32(uint32_t(int64_t(value)%3)),"Original signed division differs");divisions++;
    }
    std::cout<<"GEM_ORIGINAL_DIV_PASS cases="<<divisions<<" divisor=3\n"<<std::flush;
    const auto oracle=read(root/"cache/tests/gemfighter_palette_vectors184.bin");
    need(oracle.size()==12+128*(384+7680)&&!std::memcmp(oracle.data(),"GEMPAL01",8),"Gem palette source oracle differs");
    for(unsigned seed=0;seed<128;seed++){
        const size_t at=12+seed*(384+7680);auto image=factory;std::copy_n(oracle.begin()+at,384,image.begin()+0x2d00);
        OriginalGoldMenu menu(module,elf,image,resident,&gemfighterMenuDefinition());const auto palette=menu.gamePaletteImage();
        need(palette.size()==7680,"Gem original palette size differs");
        for(unsigned n=0;n<palette.size();n++)need(palette[n]==oracle[at+384+(n^1)],"Gem original palette differs from source execution");
        need(std::equal(menu.saveImage().begin(),menu.saveImage().end(),image.begin()),"Palette import changed saved bytes");
    }
    std::cout<<"GEM_ORIGINAL_PALETTE_PASS cases=128 bytes=7680 characters=12 saved_unchanged=true\n"<<std::flush;
    unsigned routes=0,sounds=0;
    for(unsigned route=0;route<9;route++){
        OriginalGoldMenu menu(module,elf,factory,resident,&gemfighterMenuDefinition());menu.enableAllOptions();
        menu.sound=[&](uint32_t){sounds++;};menu.soundSettings=[](uint32_t,uint32_t,uint32_t){};menu.soundTest=[](int){};menu.vibration=[](unsigned,unsigned,unsigned,unsigned){};
        auto saved=factory;menu.storage=[&](bool loading,std::span<uint8_t> image){if(loading)std::copy(saved.begin(),saved.end(),image.begin());else saved.assign(image.begin(),image.end());return true;};
        auto idle=[&](unsigned count){for(unsigned n=0;n<count;n++)menu.frame(0,0,0);};
        idle(30);need(menu.state()[0]==1&&menu.state()[1]==0&&menu.texts.size()==10,"Original Gem nine-route root did not start");
        for(unsigned n=0;n<route;n++){menu.frame(0,4,0);menu.frame(0,0,0);}
        need(menu.state()[4]==route,"Original Gem root cursor differs");
        menu.frame(0,0,0x10);idle(45);routes++;
        std::cout<<"GEM_ORIGINAL_ROUTE route="<<route<<" state=";for(auto v:menu.state())std::cout<<unsigned(v)<<',';
        std::cout<<" texts="<<menu.texts.size()<<" icons="<<menu.icons.size()<<" finished="<<menu.finished()<<'\n'<<std::flush;
        constexpr std::array<unsigned,8> modes{1,2,3,4,5,1,1,4};
        if(route<8)need(menu.state()[1]==modes[route],"Original Gem confirmation did not enter its own native subpage");
        if(route==6){need(menu.state()[2]==7,"Gem Extra did not reach its original task");for(unsigned n=0;n<6;n++){menu.frame(0,0,0,0,0,0,8,0);idle(30);need(menu.state()[7]==(n+1)%3,"Gem original three-page Extra navigation differs");}}
        if(route==7)need(menu.colorPreviewData().active,"Gem original Color Edit preview did not become active");
        if(route==8)need(menu.finished(),"Gem original Exit did not finish");
    }
    need(routes==9&&sounds,"Incomplete original component routes");
    for(unsigned choice=0;choice<3;choice++){
        OriginalGoldMenu menu(module,elf,factory,resident,&gemfighterMenuDefinition());menu.enableAllOptions();
        menu.sound=[](uint32_t){};menu.soundSettings=[](uint32_t,uint32_t,uint32_t){};
        menu.soundTest=[](int){};menu.vibration=[](unsigned,unsigned,unsigned,unsigned){};
        auto saved=factory;menu.storage=[&](bool loading,std::span<uint8_t> image){if(loading)std::copy(saved.begin(),saved.end(),image.begin());else saved.assign(image.begin(),image.end());return true;};
        auto idle=[&](unsigned count){for(unsigned n=0;n<count;n++)menu.frame(0,0,0);};
        auto press=[&](unsigned pulse,unsigned confirm=0){menu.frame(0,pulse,confirm);menu.frame(0,0,0);};
        idle(30);for(unsigned n=0;n<5;n++)press(4);press(0,0x10);idle(30);
        need(menu.state()[1]==1&&menu.state()[2]==4,"Gem native Secret preset task differs");
        for(unsigned n=0;n<choice;n++)press(4);
        press(0,0x10);idle(30);
        std::cout<<"GEM_ORIGINAL_SECRET_MODE_TRACE choice="<<choice<<" saved_mode="<<unsigned(menu.saveImage()[0x1dcb])<<" state=";
        for(auto v:menu.state())std::cout<<unsigned(v)<<',';
        std::cout<<" saved_masks=";for(unsigned n=0;n<8;n++)std::cout<<unsigned(menu.saveImage()[0x124+n])<<',';
        std::cout<<'\n'<<std::flush;
    }
    std::cout<<"GEM_ORIGINAL_COMPONENT_PASS routes=9 title_entry=false frontend_wiring=false actual_PCM=false Windows_runtime=false\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
