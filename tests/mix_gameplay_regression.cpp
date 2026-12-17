// Real pad-input regression for the gameplay handler missing in the owner's log.
#include "../src/scene_composition.h"
#include "../src/mix_training.h"
#include "../third_party/cps2recomp/runtime/native.h"
#include <sodium.h>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <map>

static std::map<uint32_t,cps2recomp::NativeFn> originalHandlers;
static std::map<uint32_t,uint64_t> handlerCalls;
static void observedHandler(cps2recomp::M68K &cpu) {
    const auto pc=cpu.pc;++handlerCalls[pc];originalHandlers.at(pc)(cpu);
}

static void capture(const std::filesystem::path &path, alpha::NativeGame &game) {
    auto pixels=alpha::ReadMixFrame(game);
    std::ofstream out(path,std::ios::binary);
    out<<"P6\n"<<cps2recomp::Video::kTurboWidth<<' '<<cps2recomp::Video::kTurboHeight<<"\n255\n";
    for(auto v:pixels){const char rgb[]{char(v),char(v>>8),char(v>>16)};out.write(rgb,3);}
    if(!out)throw std::runtime_error("MIX gameplay capture failed");
}

int main(int argc,char **argv) try {
    if(argc!=4||sodium_init()<0)return 2;
    auto assets=std::make_shared<alpha::Assets>(argv[1]);
    if(!assets->mix)throw std::runtime_error("Pinned MIX inputs required");
    alpha::NativeGame game(assets);game.wideGameplay(std::string_view(argv[3])=="16x9");
    auto &m=game.machine();const std::filesystem::path out=argv[2];std::filesystem::create_directories(out);
    const auto *productionCode=m.cpu.nativeCode;
    auto observedCode=*productionCode;
    std::vector<cps2recomp::NativeEntry> observedEntries(productionCode->entries,productionCode->entries+productionCode->entryCount);
    constexpr std::pair<uint32_t,unsigned> tables[]{{0x37f42,38},{0x3834e,121},{0x38572,36},{0x3863c,34},{0x386fc,5},{0x3874a,16},{0x387aa,2},{0x880c6,9},{0xb7932,6}};
    for(auto [base,count]:tables)for(unsigned n=0;n<count;++n){
        const uint32_t pc=(uint32_t(m.Read16(base+4*n))<<16)|m.Read16(base+4*n+2);
        auto it=std::lower_bound(observedEntries.begin(),observedEntries.end(),pc,[](const auto &row,uint32_t value){return row.address<value;});
        if(it!=observedEntries.end()&&it->address==pc&&it->fn!=observedHandler){originalHandlers[pc]=it->fn;it->fn=observedHandler;}
    }
    observedCode.entries=observedEntries.data();m.cpu.nativeCode=&observedCode;
    for(unsigned n=0;n<1900;++n){
        uint16_t p1=0,p2=0;
        for(unsigned start:{1340u,1380u})if(n>=start&&n<start+4)p2=0x400;
        if(n>=1340&&n<1344)p1=0x400;
        for(unsigned confirm:{1400u,1440u,1480u,1600u,1780u,1860u})if(n>=confirm&&n<confirm+6)p1=p2=0x10;
        if(n>=1720&&n<1752){p1=cps2recomp::kRight;p2=cps2recomp::kLeft;}
        if(n>=1800&&n<1824){p1=cps2recomp::kLeft;p2=cps2recomp::kRight;}
        m.drawing=n==180;game.step({p1,p2});if(n==180)capture(out/"boot.ppm",game);
    }
    if(!alpha::mix_training::selecting(m))throw std::runtime_error("MIX gameplay selector differs");
    bool fighting=false;unsigned active=0;
    std::ofstream trace(out/"gameplay.csv");trace<<"field,phase,step,round,p1,p2,p1_action,p2_action,objects\n";
    for(unsigned n=0;n<12000;++n){
        uint16_t p1=0,p2=0;
        if(alpha::mix_training::fighting(m)){
            fighting=true;
            // Alternate quarter circles, uppercuts, reverse quarter circles,
            // charge moves and double quarter circles through actual controls.
            const unsigned t=active%180, pattern=(active/180)%6;
            const uint16_t forward[2]{cps2recomp::kRight,cps2recomp::kLeft};
            uint16_t pads[2]{};
            for(unsigned side=0;side<2;++side){
                auto &pad=pads[side];auto f=forward[side],b=forward[1-side];
                if(pattern==0||pattern==5){
                    if(t<4)pad=cps2recomp::kDown;
                    else if(t<8)pad=cps2recomp::kDown|f;
                    else if(t<12)pad=f|cps2recomp::kPunch1;
                }else if(pattern==1){
                    if(t<4)pad=f;else if(t<8)pad=cps2recomp::kDown;
                    else if(t<12)pad=cps2recomp::kDown|f|cps2recomp::kPunch3;
                }else if(pattern==2){
                    if(t<4)pad=cps2recomp::kDown;else if(t<8)pad=cps2recomp::kDown|b;
                    else if(t<12)pad=b|cps2recomp::kKick3;
                }else if(pattern==3){
                    if(t<70)pad=b|cps2recomp::kDown;else if(t<74)pad=f|cps2recomp::kPunch2;
                }else if(pattern==4){
                    if(t<4||(t>=12&&t<16))pad=cps2recomp::kDown;
                    else if(t<8||(t>=16&&t<20))pad=cps2recomp::kDown|f;
                    else if(t<12)pad=f;else if(t<24)pad=f|cps2recomp::kPunch3;
                }
                if(t>=80&&t<84)pad|=cps2recomp::kUp;
                if(t>=86&&t<90)pad|=cps2recomp::kKick3;
            }
            p1=pads[0];p2=pads[1];
            // Keep both native fighters alive for the sustained move loop.
            m.Write16(0xff8450,0xa0);m.Write16(0xff8850,0xa0);m.Write8(0xff8109,99);m.Write8(0xff810a,60);
            ++active;
        }
        const bool picture=n==700||(fighting&&active<180&&active%4==0)||n==11999;
        m.drawing=picture;
        try{game.step({p1,p2});}catch(...){std::cerr<<"MIX_GAMEPLAY_FAILURE field="<<n<<" active="<<active<<" phase="<<std::hex<<m.Read16(0xff8000)<<'/'<<m.Read16(0xff8004)<<" p1="<<p1<<" p2="<<p2<<std::dec<<'\n';throw;}
        if(picture)capture(out/(std::to_string(n)+".ppm"),game);
        if(n%60==0||picture){
            unsigned objects=0;for(unsigned base:{0xff9400u,0xffa000u})for(unsigned i=0;i<12;++i)objects+=m.Read8(base+256*i)!=0;
            trace<<n<<','<<m.Read16(0xff8000)<<','<<m.Read16(0xff8004)<<','<<m.Read16(0xff8008)<<','<<p1<<','<<p2<<','<<m.Read16(0xff8404)<<','<<m.Read16(0xff8804)<<','<<objects<<std::endl;
        }
    }
    if(!fighting||active<9000||m.cpu.interpreted||m.soundCpu.interpreted||!handlerCalls[0x7e3a8]||!handlerCalls[0xbbf2c])throw std::runtime_error("MIX sustained gameplay did not exercise both crash regressions");
    for(auto [pc,count]:handlerCalls)std::cout<<"MIX_GAMEPLAY_HANDLER "<<std::hex<<pc<<std::dec<<" calls="<<count<<'\n';
    m.cpu.nativeCode=productionCode;
    std::cout<<"MIX_GAMEPLAY_PASS fields=12000 active="<<active<<" aspect="<<argv[3]<<" interpreted=0/0\n";
    return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
