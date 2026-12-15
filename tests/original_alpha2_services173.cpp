// Actual original Alpha2 task/input/services; private fixture, not title entry.
#include "native_options/original_alpha2.h"
#include "native_options/original_save.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sodium.h>

using namespace alpha::native_options;
static void need(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
static std::vector<uint8_t> read(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);need(bool(f),"Missing original Alpha2 fixture");return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char** argv)try{
    if((argc!=3&&argc!=4)||sodium_init()<0)return 2;
    const bool collectColor=argc==4&&std::string(argv[3])=="--collect-color";
    const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
    const auto module=read(root/"cache/anthology/modules/X_0543.dec"),elf=read(root/"cache/anthology/system/SLUS_213.17"),resident=read(root/"cache/anthology/modules/X_0203.dec");
    const std::vector<uint8_t> saved(resident.begin()+0xd010,resident.begin()+0x10010);
    for(unsigned route=0;route<9;++route){
        OriginalGoldMenu menu(module,elf,saved,resident,&alpha2MenuDefinition());menu.enableAllOptions();
        unsigned sounds=0,feedback=0;std::vector<int> commands;std::vector<bool> operations;std::vector<uint8_t> disk=saved;
        auto bind=[&](OriginalGoldMenu& m){
            m.sound=[&](uint32_t){sounds++;};m.soundSettings=[](uint32_t,uint32_t,uint32_t){};
            m.soundTest=[&](int sound){commands.push_back(sound);};
            m.vibration=[&](unsigned,unsigned,unsigned,unsigned){feedback++;};
            m.storage=[&](bool loading,std::span<uint8_t> image){operations.push_back(loading);if(loading)std::copy(disk.begin(),disk.end(),image.begin());else disk.assign(image.begin(),image.end());return true;};
        };
        bind(menu);
        auto idle=[&](unsigned n=30){while(n--)menu.frame(0,0,0);};
        auto press=[&](uint16_t pulse=0,uint16_t confirm=0){menu.frame(0,pulse,confirm);menu.frame(0,0,0);};
        idle();need(menu.texts.size()==10,"Alpha2 original all-access root is incomplete");
        for(unsigned n=0;n<route;++n)press(4);press(0,0x10);idle();
        std::cout<<"ALPHA2_NATIVE_ROUTE route="<<route<<" texts="<<menu.texts.size()<<" state=";
        for(auto v:menu.state())std::cout<<unsigned(v)<<',';std::cout<<std::endl;
        if(route==0){
            const auto before=menu.saveImage()[0x1e8c],gold=menu.saveImage()[0x1cac];press(1);
            need(menu.saveImage()[0x1e8c]==(before+1)%8&&menu.saveImage()[0x1cac]==gold,"Alpha2 difficulty edited another title's image");
        }
        if(route==1){
            const auto p1=menu.saveImage()[0x80],p2=menu.saveImage()[0x88];press(1);
            need(menu.saveImage()[0x80]==(p1+1)%18&&menu.saveImage()[0x88]==p2,"Alpha2 P1 controller profile differs");
            menu.frame(0,0,0,0,1,0);menu.frame(0,0,0);
            need(menu.saveImage()[0x88]==(p2+1)%18,"Alpha2 P2 controller profile differs");
            menu.frame(0,0,0,0,0,0,0x100,0);menu.frame(0,0,0);
            menu.frame(0,0,0,0,0,0,0,0x100);menu.frame(0,0,0);
            need(menu.saveImage()[0xc0]==1&&menu.saveImage()[0xc1]==1,"Alpha2 original raw Select rapid differs");
            for(unsigned row=0;row<8;++row){menu.frame(0,4,0,0,4,0);menu.frame(0,0,0);}
            menu.frame(0,1,0,0,1,0);menu.frame(0,0,0);
            need(menu.saveImage()[0xae]==1&&menu.saveImage()[0xaf]==1&&feedback==2,"Alpha2 own vibration fields/service differ");
            menu.frame(0,4,0,0,4,0);menu.frame(0,0,0);press(0,0x10);
            need(menu.saveImage()[0x80]==p1&&menu.saveImage()[0xc0]==0&&menu.saveImage()[0xae]==0&&menu.saveImage()[0x88]==(p2+1)%18&&menu.saveImage()[0xc1]==1&&menu.saveImage()[0xaf]==1,"Alpha2 P1 defaults changed the wrong profile");
            menu.frame(0,0,0,0,0,0x10);menu.frame(0,0,0);
            need(std::equal(saved.begin()+0x80,saved.begin()+0x90,menu.saveImage().begin()+0x80)&&!menu.saveImage()[0xc0]&&!menu.saveImage()[0xc1]&&!menu.saveImage()[0xae]&&!menu.saveImage()[0xaf],"Alpha2 original profile7 defaults did not restore independently");
        }
        if(route==2){
            const auto before=menu.saveImage()[6];press(1);need(menu.saveImage()[6]==(before^1),"Alpha2 sound mode edit differs");
            press(4);press(2);need(menu.saveImage()[7]==14&&menu.saveImage()[8]==14,"Alpha2 native sound volume differs");
            press(4);press(1);menu.frame(0x1000,0,0);menu.frame(0,0,0);
            need(!commands.empty()&&commands.back()==1,"Alpha2 original sound-test play did not request ID1");
            menu.frame(0x2000,0,0);menu.frame(0,0,0);need(commands.back()==-1,"Alpha2 original sound-test Stop differs");
        }
        if(route==3){press(1);need(menu.saveImage()[0]==1,"Alpha2 Display Adjust offset differs");}
        if(route==4){
            press(4);press(0,0x10);idle();need(operations==std::vector<bool>{false}&&menu.storageStatus=="SAVE COMPLETE","Alpha2 original SAVE failed");
            disk[0x1e8c]^=1;press(8);press(0,0x10);idle();need(menu.saveImage()[0x1e8c]==disk[0x1e8c]&&menu.storageStatus=="LOAD COMPLETE","Alpha2 original LOAD failed");
            press(4);press(4);press(1);idle();need(menu.saveImage()[9]==1&&disk[9]==1,"Alpha2 AUTO SAVE ON setup failed");
        }
        if(route==5)need(menu.state()[1]==1&&menu.state()[2]==4,"Alpha2 Secret route did not use its original task");
        if(route==6){const auto before=menu.saveImage()[0x1e96];press(1);need(menu.saveImage()[0x1e96]==(before^1),"Alpha2 own Extra flag edit differs");}
        if(route==7){
            need(menu.colorPreviewData().active&&menu.colorPreviewData().objects.size()>36,"Alpha2 original Color Edit did not publish native actor objects");
            const auto palettes=menu.gamePaletteImage();need(palettes.size()==24*960,"Alpha2 source palette size differs");
            std::ofstream f(out/"Alpha2_Imported_Palettes.bin",std::ios::binary);f.write(reinterpret_cast<const char*>(palettes.data()),palettes.size());
            if(collectColor){
                std::ofstream stream(out/"Alpha2_All_Original_Previews.bin",std::ios::binary);stream.write("A2NCLR01",8);
                auto put=[&](uint32_t v,unsigned count){for(unsigned n=0;n<count;++n)stream.put(char(v>>(8*n)));};
                for(unsigned character=0;character<23;++character){
                    need(menu.colorPreviewData().character==character,"Alpha2 original Color Player navigation differs");
                    for(unsigned row=0;row<5;++row)press(4);
                    for(unsigned sample=0;sample<6;++sample){
                        need(menu.colorPreviewData().sample==sample,"Alpha2 original Color Sample navigation differs");
                        for(unsigned field=0;field<32;++field){
                            menu.frame(0,0,0);const auto current=menu.colorPreviewData();
                            need(current.active&&current.objects.size()>36&&current.palette.size()==96,"Alpha2 original Color packet is incomplete");
                            put(character,1);put(sample,1);put(field,2);put(current.objects.size(),4);
                            stream.write(reinterpret_cast<const char*>(current.actor.data()),64);
                            stream.write(reinterpret_cast<const char*>(current.palette.data()),current.palette.size());
                            stream.write(reinterpret_cast<const char*>(current.objects.data()),current.objects.size());
                        }
                        press(1);
                    }
                    for(unsigned row=0;row<5;++row)press(8);press(1);
                }
                need(bool(stream),"Alpha2 original Color collection write failed");
                std::cout<<"ALPHA2_ORIGINAL_COLOR_COLLECTION characters=23 samples=6 fields=32 records=4416 own_original_inputs=true\n";
            }
        }
        if(route==8){need(menu.finished(),"Alpha2 original Exit did not finish its task");continue;}
        const auto snapshot=menu.snapshot();OriginalGoldMenu restored(module,elf,saved,resident,&alpha2MenuDefinition());bind(restored);restored.restoreSnapshot(snapshot);
        menu.frame(0,0,0);restored.frame(0,0,0);need(menu.snapshot()==restored.snapshot(),"Alpha2 original task restoration differs");
        std::cout<<"ALPHA2_NATIVE_SERVICE route="<<route<<" exact_restore=true sounds="<<sounds<<" feedback="<<feedback<<std::endl;
    }
    std::cout<<"ALPHA2_NATIVE_SERVICE_PASS routes=9 original_source=true all_access=true own_settings=true own_controller_profile7=true native_sound_command=true native_storage=true own_palettes=true local_task_restore=true title_path_pending=true\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
