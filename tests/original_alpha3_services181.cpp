// Actual original Alpha3 task/input/services; private fixture, not title entry.
#include "native_options/original_alpha3.h"
#include "native_options/original_save.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sodium.h>
#include <cstdlib>
#include <map>
#include <tuple>
#ifdef ORIGINAL_MENU_VIDEO
#include "native_options/original_menu_video.h"
#include <SDL3/SDL.h>
#endif

using namespace alpha::native_options;
static void need(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
static std::vector<uint8_t> read(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);need(bool(f),"Missing original Alpha3 fixture");return {std::istreambuf_iterator<char>(f),{}};}
static std::map<std::tuple<uint32_t,uint32_t,unsigned>,uint64_t> traceReads;
static bool traceDispatch(Context& c){
    auto reader=c.read;const auto pc=c.pc;
    c.read=[reader,pc](uint32_t at,unsigned n){const auto value=reader(at,n);
        if(pc>=0x2ec5c0&&pc<0x2f3000&&(at<0x1f0000||at>=0x88c700)&&at<0x1e00000)traceReads[{pc,at,n}]=value;
        return value;};
    const bool result=alpha3MenuDefinition().dispatch(c);c.read=reader;return result;
}
int main(int argc,char** argv)try{
    if((argc!=3&&argc!=4)||sodium_init()<0)return 2;
    const bool collectColor=argc==4&&std::string(argv[3])=="--collect-color";
    if(argc==4&&!collectColor)return 2;
    const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
#ifdef ORIGINAL_MENU_VIDEO
    need(SDL_Init(SDL_INIT_VIDEO),"SDL private diagnostic initialization failed");
    auto* surface=SDL_CreateSurface(1920,1080,SDL_PIXELFORMAT_RGBA32);need(surface,"Private menu surface failed");
    auto* renderer=SDL_CreateSoftwareRenderer(surface);need(renderer,"Private menu renderer failed");
    OriginalMenuResources resources(root/"cache/menu/native-options",OriginalMenuTitle::Alpha3);
    OriginalMenuVideo video(renderer,resources);
    auto capture=[&](const OriginalGoldMenu& m,const std::string& name){
        SDL_SetRenderDrawColor(renderer,0,0,0,255);SDL_RenderClear(renderer);video.draw(m,1920,1080,false);SDL_RenderPresent(renderer);
        need(SDL_SaveBMP(surface,(out/(name+".bmp")).c_str()),"Private menu capture failed");};
#endif
    const auto module=read(root/"cache/anthology/modules/X_0253.dec"),elf=read(root/"cache/anthology/system/SLUS_213.17"),resident=read(root/"cache/anthology/modules/X_0203.dec");
    const auto frames=read(root/"cache/menu/native-options/alpha3-frames.bin");
    const std::vector<uint8_t> saved(resident.begin()+0xd010,resident.begin()+0x10010);
    auto rejects=[&](auto run){try{run();}catch(const std::runtime_error&){return;}throw std::runtime_error("Missing or altered original frame coordinates accepted");};
    rejects([&]{OriginalGoldMenu bad(module,elf,saved,resident,&alpha3MenuDefinition());});
    auto damagedFrames=frames;damagedFrames[0]^=1;
    rejects([&]{OriginalGoldMenu bad(module,elf,saved,resident,&alpha3MenuDefinition(),damagedFrames);});
    for(unsigned route=0;route<9;++route){
        auto definition=alpha3MenuDefinition();if(route==7&&std::getenv("ALPHA3_TRACE_COLOR"))definition.dispatch=traceDispatch;
        OriginalGoldMenu menu(module,elf,saved,resident,&definition,frames);menu.enableAllOptions();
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
        idle();need(menu.texts.size()==10,"Alpha3 original all-access root is incomplete");
        for(unsigned n=0;n<route;++n)press(4);press(0,0x10);idle();
        std::cout<<"ALPHA3_NATIVE_ROUTE route="<<route<<" texts="<<menu.texts.size()<<" state=";
        for(auto v:menu.state())std::cout<<unsigned(v)<<',';std::cout<<std::endl;
#ifdef ORIGINAL_MENU_VIDEO
        if(route!=8)capture(menu,"Alpha3_Original_Menu_"+std::to_string(route));
#endif
        if(route==0){
            const auto before=menu.saveImage()[0x33c],gold=menu.saveImage()[0x1cac];press(1);
            need(menu.saveImage()[0x33c]==(before+1)%8&&menu.saveImage()[0x1cac]==gold,"Alpha3 difficulty edited another title's image");
        }
        if(route==1){
            const auto p1=menu.saveImage()[0x30],p2=menu.saveImage()[0x38];press(1);
            need(menu.saveImage()[0x30]==(p1+1)%18&&menu.saveImage()[0x38]==p2,"Alpha3 P1 controller profile differs");
            menu.frame(0,0,0,0,1,0);menu.frame(0,0,0);
            need(menu.saveImage()[0x38]==(p2+1)%18,"Alpha3 P2 controller profile differs");
            menu.frame(0,0,0,0,0,0,0x100,0);menu.frame(0,0,0);
            menu.frame(0,0,0,0,0,0,0,0x100);menu.frame(0,0,0);
            need(menu.saveImage()[0xb6]==1&&menu.saveImage()[0xb7]==1,"Alpha3 original raw Select rapid differs");
            for(unsigned row=0;row<8;++row){menu.frame(0,4,0,0,4,0);menu.frame(0,0,0);}
            menu.frame(0,1,0,0,1,0);menu.frame(0,0,0);
            need(menu.saveImage()[0xa4]==1&&menu.saveImage()[0xa5]==1&&feedback==2,"Alpha3 own vibration fields/service differ");
            menu.frame(0,4,0,0,4,0);menu.frame(0,0,0);press(0,0x10);
            need(menu.saveImage()[0x30]==p1&&menu.saveImage()[0xb6]==0&&menu.saveImage()[0xa4]==0&&menu.saveImage()[0x38]==(p2+1)%18&&menu.saveImage()[0xb7]==1&&menu.saveImage()[0xa5]==1,"Alpha3 P1 defaults changed the wrong profile");
            menu.frame(0,0,0,0,0,0x10);menu.frame(0,0,0);
            need(std::equal(saved.begin()+0x30,saved.begin()+0x40,menu.saveImage().begin()+0x30)&&!menu.saveImage()[0xb6]&&!menu.saveImage()[0xb7]&&!menu.saveImage()[0xa4]&&!menu.saveImage()[0xa5],"Alpha3 original profile2 defaults did not restore independently");
        }
        if(route==2){
            const auto before=menu.saveImage()[6];press(1);need(menu.saveImage()[6]==(before^1),"Alpha3 sound mode edit differs");
            press(4);press(2);need(menu.saveImage()[7]==14&&menu.saveImage()[8]==14,"Alpha3 native sound volume differs");
            press(4);press(1);menu.frame(0x1000,0,0);menu.frame(0,0,0);
            need(!commands.empty()&&commands.back()==1,"Alpha3 original sound-test play did not request ID1");
            menu.frame(0x2000,0,0);menu.frame(0,0,0);need(commands.back()==-1,"Alpha3 original sound-test Stop differs");
        }
        if(route==3){press(1);need(menu.saveImage()[0]==1,"Alpha3 Display Adjust offset differs");}
        if(route==4){
            press(4);press(0,0x10);idle();need(operations==std::vector<bool>{false}&&menu.storageStatus=="SAVE COMPLETE","Alpha3 original SAVE failed");
            disk[0x33c]^=1;press(8);press(0,0x10);idle();need(menu.saveImage()[0x33c]==disk[0x33c]&&menu.storageStatus=="LOAD COMPLETE","Alpha3 original LOAD failed");
            press(4);press(4);press(1);idle();need(menu.saveImage()[9]==1&&disk[9]==1,"Alpha3 AUTO SAVE ON setup failed");
        }
        if(route==5)need(menu.state()[1]==1&&menu.state()[2]==4,"Alpha3 original Secret route differs");
        if(route==6){
            for(unsigned page=0;page<3;++page){
                need(menu.state()[7]==page,"Alpha3 original Extra page differs");
                const auto before=menu.saveImage()[0x346+page];press(1);
                need(menu.saveImage()[0x346+page]==(before^1),"Alpha3 own Extra flag edit differs");
                // Original574E38..574EA4 reads raw PS2 Triangle/L2 edges, not the
                // game action assignments. This executes its DIV-by3 path.
                menu.frame(0,0,0,0,0,0,8,0);menu.frame(0,0,0);idle();
            }
            need(menu.state()[7]==0,"Alpha3 original Extra next did not wrap2to0");
            for(unsigned expected:{2u,1u,0u}){
                menu.frame(0,0,0,0,0,0,4,0);menu.frame(0,0,0);idle();
                need(menu.state()[7]==expected,"Alpha3 original Extra previous-page signed division differs");
            }
        }
        if(route==7){
            need(menu.colorPreviewData().active&&menu.colorPreviewData().objects.size()>36,"Alpha3 original Color Edit did not publish native actor objects");
            const auto palettes=menu.gamePaletteImage();need(palettes.size()==0x6940,"Alpha3 source palette size differs");
            std::ofstream f(out/"Alpha3_Imported_Palettes.bin",std::ios::binary);f.write(reinterpret_cast<const char*>(palettes.data()),palettes.size());
            need(menu.colorPreviewData().palette.size()==96,"Alpha3 preview palette is incomplete");
            need(menu.colorPreviewData().packetBase!=0,"Alpha3 original preview packet base is absent");
            if(collectColor){
                for(unsigned row=0;row<5;++row)press(4);
                unsigned records=0,characters=0;uint64_t visited=0;
                std::ofstream stream(out/"Alpha3_All_Original_Previews.bin",std::ios::binary);stream.write("A3NCLR01",8);
                auto put=[&](uint32_t value,unsigned count){for(unsigned n=0;n<count;++n)stream.put(char(value>>(8*n)));};
                for(unsigned ordinal=0;ordinal<64;++ordinal){
                    if(ordinal)for(unsigned row=0;row<5;++row)press(4);
                    const unsigned character=menu.colorPreviewData().character;
                    need(character<31&&!(visited&(uint64_t(1)<<character)),"Alpha3 original Color Player cycle repeated before wrapping");
                    visited|=uint64_t(1)<<character;++characters;
                    unsigned samples=0;
                    do{press(1);++samples;need(samples<=16,"Alpha3 original sample cycle is unbounded");}
                    while(menu.colorPreviewData().sample!=0);
                    std::cout<<"ALPHA3_COLOR_CHARACTER character="<<character<<" samples="<<samples<<std::endl;
                    for(unsigned sample=0;sample<samples;++sample){
                        need(menu.colorPreviewData().sample==sample,"Alpha3 original Color Sample navigation differs");
                        for(unsigned field=0;field<32;++field){
                            menu.frame(0,0,0);const auto packet=menu.colorPreviewData();
                            need(packet.active&&packet.objects.size()>36&&packet.palette.size()==96,"Alpha3 original Color packet is incomplete");
                            put(character,1);put(sample,1);put(field,2);put(packet.objects.size(),4);
                            stream.write(reinterpret_cast<const char*>(packet.actor.data()),64);
                            stream.write(reinterpret_cast<const char*>(packet.palette.data()),packet.palette.size());
                            stream.write(reinterpret_cast<const char*>(packet.objects.data()),packet.objects.size());
                            ++records;
                        }
                        press(1);
                    }
                    need(menu.colorPreviewData().sample==0,"Alpha3 Color sample cycle differs across characters");
                    for(unsigned row=0;row<5;++row)press(8);press(1);
                    if(menu.colorPreviewData().character==0)break;
                }
                need(menu.colorPreviewData().character==0,"Alpha3 original Color Player cycle did not wrap");
                need(bool(stream),"Alpha3 original Color collection write failed");
                std::cout<<"ALPHA3_ORIGINAL_COLOR_COLLECTION characters="<<characters<<" own_per_character_sample_cycles=true fields=32 records="<<records<<" own_original_inputs=true\n";
            }
        }
        if(route==8){need(menu.finished(),"Alpha3 original Exit did not finish its task");continue;}
        const auto snapshot=menu.snapshot();OriginalGoldMenu restored(module,elf,saved,resident,&alpha3MenuDefinition(),frames);bind(restored);restored.restoreSnapshot(snapshot);
        menu.frame(0,0,0);restored.frame(0,0,0);need(menu.snapshot()==restored.snapshot(),"Alpha3 original task restoration differs");
        std::cout<<"ALPHA3_NATIVE_SERVICE route="<<route<<" exact_restore=true sounds="<<sounds<<" feedback="<<feedback<<std::endl;
    }
    for(const auto& [key,value]:traceReads){const auto [pc,at,n]=key;std::cout<<"ALPHA3_SOURCE_READ pc="<<std::hex<<pc<<" address="<<at<<" bytes="<<n<<" value="<<value<<std::dec<<'\n';}
    std::cout<<"ALPHA3_NATIVE_SERVICE_PASS routes=9 original_source=true all_access=true own_settings=true own_controller_profile2=true native_sound_command=true native_storage=true own_palettes=true local_task_restore=true title_path_pending=true\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
