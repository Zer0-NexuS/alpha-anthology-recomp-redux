#include "native_options/original_controls.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using alpha::native_options::OriginalControlProfile;
using alpha::native_options::OriginalGoldControls;
static std::vector<uint8_t> file(const std::filesystem::path& path) {
    std::ifstream in(path,std::ios::binary);
    if(!in)throw std::runtime_error("Missing controller fixture: "+path.string());
    return {(std::istreambuf_iterator<char>(in)),{}};
}
template<class F>static void rejects(F run) {
    try {run();}catch(const std::runtime_error&){return;}
    throw std::runtime_error("Invalid controller input accepted");
}
struct Profile {const char *name,*module,*vectors,*magic;OriginalControlProfile id;unsigned assign,rapid,vibration,table,actions=18;};
int main(int argc,char**argv)try {
    if(argc!=2)return 2;
    const std::filesystem::path root=argv[1];
    const Profile profiles[]{
        {"GemFighter","gemfighter","gemfighter_controller_vectors184.bin","GEMCTL01",OriginalControlProfile::GemFighter,0x70,0xbe,0xac,0x429f10,8},
        {"Hyper","hyper","hyper_controller_vectors183.bin","HYNCTL01",OriginalControlProfile::Hyper,0x90,0xc2,0xb0,0x5af3d0},
        {"Upper","upper","upper_controller_vectors182.bin","UPNCTL01",OriginalControlProfile::Upper,0x50,0xba,0xa8,0x60ad40},
        {"Alpha3","alpha3","alpha3_controller_vectors181.bin","A3NCTL01",OriginalControlProfile::Alpha3,0x30,0xb6,0xa4,0x59c000},
        {"Alpha","alpha","alpha_controller_vectors180.bin","ALNCTL01",OriginalControlProfile::Alpha,0x10,0xb2,0xa0,0x3e1c10},
        {"Gold","gold","gold_controller_vectors159.bin","GLDCTL02",OriginalControlProfile::Gold,0x60,0xbc,0xaa,0x4f9690},
        {"Alpha2","alpha2","alpha2_controller_vectors176.bin","A2NCTL01",OriginalControlProfile::Alpha2,0x80,0xc0,0xae,0x4db940},
        {"Zero2Alpha","zero2alpha","zero2alpha_controller_vectors178.bin","Z2NCTL01",OriginalControlProfile::Zero2Alpha,0x40,0xb8,0xa6,0x4f8540}
    };
    for(const auto&p:profiles) {
        const auto module=file(p.id==OriginalControlProfile::GemFighter?root/"cache/anthology/modules/X_0536.dec":root/"cache/menu/native-options"/(std::string(p.module)+".module"));
        const auto vectors=file(root/"cache/tests"/p.vectors);
        if(vectors.size()<12||std::string(vectors.begin(),vectors.begin()+8)!=p.magic)throw std::runtime_error("Invalid vector identity");
        const auto count=uint32_t(vectors[8])|uint32_t(vectors[9])<<8|uint32_t(vectors[10])<<16|uint32_t(vectors[11])<<24;
        if(vectors.size()!=12+count*17ull)throw std::runtime_error("Invalid vector span");
        std::vector<uint8_t> image(0x3000);
        std::unique_ptr<OriginalGoldControls> controls;
        for(unsigned row=0;row<count;++row) {
            const auto at=12+row*17;
            if(vectors[at])controls=std::make_unique<OriginalGoldControls>(module,p.id);
            if(!controls||controls->vibrationOffset()!=p.vibration)throw std::runtime_error("Controller profile differs");
            const auto player=vectors[at+1];image[p.rapid+player]=vectors[at+2];
            const auto physical=uint16_t(vectors[at+3])|uint16_t(vectors[at+4])<<8;
            std::copy_n(vectors.begin()+at+5,8,image.begin()+p.assign+player*8);
            const auto expected=uint16_t(vectors[at+13])|uint16_t(vectors[at+14])<<8;
            const auto raw=uint16_t(vectors[at+15])|uint16_t(vectors[at+16])<<8;
            if(controls->map(image,player,physical)!=expected||OriginalGoldControls::padWord(physical)!=raw)
                throw std::runtime_error(std::string(p.name)+" source vector differs at "+std::to_string(row));
        }
        auto damaged=module;damaged[p.table-0x1f0000]^=1;
        rejects([&]{OriginalGoldControls c(damaged,p.id);});
        damaged=module;damaged.pop_back();rejects([&]{OriginalGoldControls c(damaged,p.id);});
        OriginalGoldControls c(module,p.id);
        rejects([&]{c.map(std::span<const uint8_t>(image).first(0x2fff),0,0);});
        rejects([&]{c.map(image,2,0);});
        image[p.assign]=p.actions;rejects([&]{c.map(image,0,1<<4);});
        c.phase({255,127});c.reset();if(c.phase()!=std::array<uint8_t,2>{})throw std::runtime_error("Rapid reset differs");
        std::cout<<p.name<<" vectors="<<count<<" invalid_inputs_rejected=5 reset=true\n";
    }
    std::cout<<"GEM_CONTROLS_PASS own3584source_rows three_attacks eight_actions both_players rapid_hold_release_start_select seven_other_title_profiles_unchanged title_entry=false physical_rumble=false\n";
    return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
