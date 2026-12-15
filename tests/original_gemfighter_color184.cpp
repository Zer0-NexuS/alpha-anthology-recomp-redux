// Collect actual compiled-original Color output using original menu input only.
#include "native_options/original_gemfighter.h"
#include <sodium.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace alpha::native_options;
static void need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
static std::vector<uint8_t> read(const std::filesystem::path&p){std::ifstream f(p,std::ios::binary);need(bool(f),"Missing own Gem Color input");return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char**argv)try{
    if(argc!=3||sodium_init()<0)return 2;
    const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
    const auto module=read(root/"cache/anthology/modules/X_0536.dec"),resident=read(root/"cache/menu/native-options/resident.module"),elf=read(root/"cache/menu/native-options/system.elf");
    const std::vector<uint8_t> factory(resident.begin()+0xd010,resident.begin()+0x10010);
    OriginalGoldMenu menu(module,elf,factory,resident,&gemfighterMenuDefinition());menu.enableAllOptions();
    menu.sound=[](uint32_t){};menu.soundSettings=[](uint32_t,uint32_t,uint32_t){};menu.soundTest=[](int){};menu.vibration=[](unsigned,unsigned,unsigned,unsigned){};
    auto idle=[&](unsigned fields=30){while(fields--)menu.frame(0,0,0);};auto press=[&](unsigned pulse,unsigned confirm=0){menu.frame(0,pulse,confirm);menu.frame(0,0,0);};
    idle();for(unsigned n=0;n<7;n++)press(4);press(0,0x10);idle(45);
    auto preview=menu.colorPreviewData();need(preview.active,"Original Gem Color did not enter");
    std::cout<<"GEM_COLOR_ENTER character="<<preview.character<<" sample="<<preview.sample<<" objects="<<preview.objects.size()<<" palette="<<preview.palette.size()<<" packet="<<std::hex<<preview.packetBase<<" end="<<preview.packetEnd<<std::dec<<std::endl;
    need(preview.objects.size()>36&&preview.palette.size()==96,"Gem original Color did not publish its own actor objects");
    std::ofstream stream(out/"GemFighter_All_Original_Previews.bin",std::ios::binary);stream.write("GEMCLR01",8);
    auto put=[&](uint32_t value,unsigned count){for(unsigned n=0;n<count;n++)stream.put(char(value>>(8*n)));};
    unsigned records=0;std::vector<unsigned> counts;
    for(unsigned character=0;character<12;character++){
        need(menu.colorPreviewData().character==character,"Gem original Player row navigation differs");
        for(unsigned row=0;row<5;row++)press(4);
        unsigned samples=0;
        do{
            need(samples<16&&menu.colorPreviewData().sample==samples,"Gem original Sample period escaped its own bound");
            for(unsigned field=0;field<32;field++){
                menu.frame(0,0,0);const auto current=menu.colorPreviewData();
                need(current.active&&current.character==character&&current.sample==samples&&current.objects.size()>36&&current.palette.size()==96,"Gem Color preview record is incomplete");
                put(character,1);put(samples,1);put(field,2);put(current.objects.size(),4);
                stream.write(reinterpret_cast<const char*>(current.actor.data()),64);stream.write(reinterpret_cast<const char*>(current.palette.data()),96);stream.write(reinterpret_cast<const char*>(current.objects.data()),current.objects.size());records++;
            }
            samples++;press(1);
        }while(menu.colorPreviewData().sample!=0);
        need(samples>1,"Gem original Color Sample did not advance");counts.push_back(samples);
        std::cout<<"GEM_COLOR_CHARACTER character="<<character<<" samples="<<samples<<" fields_each=32"<<std::endl;
        for(unsigned row=0;row<5;row++)press(8);press(1);
    }
    need(menu.colorPreviewData().character==0&&bool(stream),"Gem Color Player loop or file write did not complete");stream.close();
    const auto snapshot=menu.snapshot();OriginalGoldMenu restored(module,elf,factory,resident,&gemfighterMenuDefinition());restored.restoreSnapshot(snapshot);menu.frame(0,0,0);restored.frame(0,0,0);need(menu.snapshot()==restored.snapshot(),"Gem original Color task restore differs");
    std::cout<<"GEM_COLOR_COLLECTION_PASS characters=12 records="<<records<<" original_inputs_only=true sample_periods=";for(auto n:counts)std::cout<<n<<',';std::cout<<" task_restore=true actual_SDL_pixels=false Windows_runtime=false\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
