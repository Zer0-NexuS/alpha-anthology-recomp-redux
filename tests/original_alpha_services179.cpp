// Actual original Alpha task/input/services; private fixture, not title entry.
#include "native_options/original_alpha.h"
#include "native_options/original_save.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sodium.h>

using namespace alpha::native_options;
static void need(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
static std::vector<uint8_t> read(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);need(bool(f),"Missing original Alpha fixture");return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char** argv)try{
    if((argc!=3&&argc!=4)||sodium_init()<0)return 2;
    const bool collectColor=argc==4&&std::string(argv[3])=="--collect-color";
    const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
    const auto module=read(root/"cache/anthology/modules/X_0206.dec"),elf=read(root/"cache/anthology/system/SLUS_213.17"),resident=read(root/"cache/anthology/modules/X_0203.dec");
    const std::vector<uint8_t> saved(resident.begin()+0xd010,resident.begin()+0x10010);
    for(unsigned route=0;route<9;++route){
        OriginalGoldMenu menu(module,elf,saved,resident,&alphaMenuDefinition());menu.enableAllOptions();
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
        idle();need(menu.texts.size()==10,"Alpha original all-access root is incomplete");
        for(unsigned n=0;n<route;++n)press(4);press(0,0x10);idle();
        std::cout<<"ALPHA_NATIVE_ROUTE route="<<route<<" texts="<<menu.texts.size()<<" state=";
        for(auto v:menu.state())std::cout<<unsigned(v)<<',';std::cout<<std::endl;
        if(route==0){
            const auto before=menu.saveImage()[0x15c],gold=menu.saveImage()[0x1cac];press(1);
            need(menu.saveImage()[0x15c]==(before+1)%8&&menu.saveImage()[0x1cac]==gold,"Alpha difficulty edited another title's image");
        }
        if(route==1){
            const auto p1=menu.saveImage()[0x10],p2=menu.saveImage()[0x18];press(1);
            need(menu.saveImage()[0x10]==(p1+1)%18&&menu.saveImage()[0x18]==p2,"Alpha P1 controller profile differs");
            menu.frame(0,0,0,0,1,0);menu.frame(0,0,0);
            need(menu.saveImage()[0x18]==(p2+1)%18,"Alpha P2 controller profile differs");
            menu.frame(0,0,0,0,0,0,0x100,0);menu.frame(0,0,0);
            menu.frame(0,0,0,0,0,0,0,0x100);menu.frame(0,0,0);
            need(menu.saveImage()[0xb2]==1&&menu.saveImage()[0xb3]==1,"Alpha original raw Select rapid differs");
            for(unsigned row=0;row<8;++row){menu.frame(0,4,0,0,4,0);menu.frame(0,0,0);}
            menu.frame(0,1,0,0,1,0);menu.frame(0,0,0);
            need(menu.saveImage()[0xa0]==1&&menu.saveImage()[0xa1]==1&&feedback==2,"Alpha own vibration fields/service differ");
            menu.frame(0,4,0,0,4,0);menu.frame(0,0,0);press(0,0x10);
            need(menu.saveImage()[0x10]==p1&&menu.saveImage()[0xb2]==0&&menu.saveImage()[0xa0]==0&&menu.saveImage()[0x18]==(p2+1)%18&&menu.saveImage()[0xb3]==1&&menu.saveImage()[0xa1]==1,"Alpha P1 defaults changed the wrong profile");
            menu.frame(0,0,0,0,0,0x10);menu.frame(0,0,0);
            need(std::equal(saved.begin()+0x10,saved.begin()+0x20,menu.saveImage().begin()+0x10)&&!menu.saveImage()[0xb2]&&!menu.saveImage()[0xb3]&&!menu.saveImage()[0xa0]&&!menu.saveImage()[0xa1],"Alpha original profile0 defaults did not restore independently");
        }
        if(route==2){
            const auto before=menu.saveImage()[6];press(1);need(menu.saveImage()[6]==(before^1),"Alpha sound mode edit differs");
            press(4);press(2);need(menu.saveImage()[7]==14&&menu.saveImage()[8]==14,"Alpha native sound volume differs");
            press(4);press(1);menu.frame(0x1000,0,0);menu.frame(0,0,0);
            need(!commands.empty()&&commands.back()==1,"Alpha original sound-test play did not request ID1");
            menu.frame(0x2000,0,0);menu.frame(0,0,0);need(commands.back()==-1,"Alpha original sound-test Stop differs");
        }
        if(route==3){press(1);need(menu.saveImage()[0]==1,"Alpha Display Adjust offset differs");}
        if(route==4){
            press(4);press(0,0x10);idle();need(operations==std::vector<bool>{false}&&menu.storageStatus=="SAVE COMPLETE","Alpha original SAVE failed");
            disk[0x15c]^=1;press(8);press(0,0x10);idle();need(menu.saveImage()[0x15c]==disk[0x15c]&&menu.storageStatus=="LOAD COMPLETE","Alpha original LOAD failed");
            press(4);press(4);press(1);idle();need(menu.saveImage()[9]==1&&disk[9]==1,"Alpha AUTO SAVE ON setup failed");
        }
        if(route==5){
            need(menu.state()[1]==1&&menu.state()[2]==4,"Alpha Secret route did not use its original task");
            auto trace=[&](const char* phase){
                std::cout<<"ALPHA_SECRET_TRACE phase="<<phase<<" state=";
                for(auto v:menu.state())std::cout<<unsigned(v)<<',';
                std::cout<<" secret=";for(unsigned n=0;n<8;++n)std::cout<<unsigned(menu.saveImage()[0x16c+n])<<',';
                std::cout<<'\n';for(const auto& text:menu.texts){std::cout<<"TEXT ";for(auto c:text.shiftJis)std::cout<<(c>=32&&c<127?char(c):'?');std::cout<<'\n';}
            };
            trace("entry");press(4);press(4);press(4);trace("down3_customize");press(0,0x10);idle();trace("confirm1");
            press(0,0x10);idle();trace("confirm2");press(1);press(0,0x10);idle();trace("edit");
            need(menu.saveImage()[0x16c]==3,"Alpha original Secret CUSTOMIZE did not toggle flags0/1");
        }
        if(route==6){
            for(unsigned page=0;page<3;++page){
                need(menu.state()[7]==page,"Alpha original Extra page differs");
                const auto before=menu.saveImage()[0x166+page];press(1);
                need(menu.saveImage()[0x166+page]==(before^1),"Alpha own Extra flag edit differs");
                // Original3D4B18/5C reads raw PS2 Triangle/L2 edges, not the
                // game action assignments. This executes its DIV-by3 path.
                menu.frame(0,0,0,0,0,0,8,0);menu.frame(0,0,0);idle();
            }
            need(menu.state()[7]==0,"Alpha original Extra next did not wrap2to0");
            for(unsigned expected:{2u,1u,0u}){
                menu.frame(0,0,0,0,0,0,4,0);menu.frame(0,0,0);idle();
                need(menu.state()[7]==expected,"Alpha original Extra previous-page signed division differs");
            }
        }
        if(route==7){
            need(menu.colorPreviewData().active&&menu.colorPreviewData().objects.size()>36,"Alpha original Color Edit did not publish native actor objects");
            const auto palettes=menu.gamePaletteImage();need(palettes.size()==13*1024,"Alpha source palette size differs");
            std::ofstream f(out/"Alpha_Imported_Palettes.bin",std::ios::binary);f.write(reinterpret_cast<const char*>(palettes.data()),palettes.size());
            if(collectColor){
                std::ofstream stream(out/"Alpha_All_Original_Previews.bin",std::ios::binary);stream.write("ALNCLR01",8);
                auto put=[&](uint32_t v,unsigned count){for(unsigned n=0;n<count;++n)stream.put(char(v>>(8*n)));};
                for(unsigned character=0;character<13;++character){
                    need(menu.colorPreviewData().character==character,"Alpha original Color Player navigation differs");
                    for(unsigned row=0;row<5;++row)press(4);
                    for(unsigned sample=0;sample<4;++sample){
                        need(menu.colorPreviewData().sample==sample,"Alpha original Color Sample navigation differs");
                        for(unsigned field=0;field<32;++field){
                            menu.frame(0,0,0);const auto current=menu.colorPreviewData();
                            need(current.active&&current.objects.size()>36&&current.palette.size()==96,"Alpha original Color packet is incomplete");
                            put(character,1);put(sample,1);put(field,2);put(current.objects.size(),4);
                            stream.write(reinterpret_cast<const char*>(current.actor.data()),64);
                            stream.write(reinterpret_cast<const char*>(current.palette.data()),current.palette.size());
                            stream.write(reinterpret_cast<const char*>(current.objects.data()),current.objects.size());
                        }
                        press(1);
                    }
                    for(unsigned row=0;row<5;++row)press(8);press(1);
                }
                need(bool(stream),"Alpha original Color collection write failed");
                std::cout<<"ALPHA_ORIGINAL_COLOR_COLLECTION characters=13 samples=4 fields=32 records=1664 own_original_inputs=true\n";
            }
        }
        if(route==8){need(menu.finished(),"Alpha original Exit did not finish its task");continue;}
        const auto snapshot=menu.snapshot();OriginalGoldMenu restored(module,elf,saved,resident,&alphaMenuDefinition());bind(restored);restored.restoreSnapshot(snapshot);
        menu.frame(0,0,0);restored.frame(0,0,0);need(menu.snapshot()==restored.snapshot(),"Alpha original task restoration differs");
        std::cout<<"ALPHA_NATIVE_SERVICE route="<<route<<" exact_restore=true sounds="<<sounds<<" feedback="<<feedback<<std::endl;
    }
    std::cout<<"ALPHA_NATIVE_SERVICE_PASS routes=9 original_source=true all_access=true own_settings=true own_controller_profile0=true native_sound_command=true native_storage=true own_palettes=true local_task_restore=true title_path_pending=true\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
