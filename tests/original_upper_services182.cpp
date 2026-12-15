// Upper own original nine routes and native data services. Component scope.
#include "native_options/original_upper.h"
#include <sodium.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#ifdef ORIGINAL_MENU_VIDEO
#include "native_options/original_menu_video.h"
#include <SDL3/SDL.h>
#endif
using namespace alpha::native_options;
static void need(bool b,const char*s){if(!b)throw std::runtime_error(s);}
static std::vector<uint8_t> read(const std::filesystem::path&p){std::ifstream f(p,std::ios::binary);need(bool(f),"Missing Upper source asset");return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char**argv)try{
 if(argc!=3||sodium_init()<0)return 2;const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
#ifdef ORIGINAL_MENU_VIDEO
 need(SDL_Init(SDL_INIT_VIDEO),"Upper private video initialization failed");
 auto* surface=SDL_CreateSurface(1920,1080,SDL_PIXELFORMAT_RGBA32);need(surface,"Upper private surface failed");
 auto* renderer=SDL_CreateSoftwareRenderer(surface);need(renderer,"Upper private renderer failed");
 OriginalMenuResources resources(root/"cache/menu/native-options",OriginalMenuTitle::Upper);OriginalMenuVideo video(renderer,resources);
 auto capture=[&](const OriginalGoldMenu&m,const std::string&name){SDL_SetRenderDrawColor(renderer,0,0,0,255);SDL_RenderClear(renderer);video.draw(m,1920,1080,false);SDL_RenderPresent(renderer);need(SDL_SaveBMP(surface,(out/(name+".bmp")).c_str()),"Upper capture failed");};
#endif
 const auto module=read(root/"cache/menu/native-options/upper.module"),elf=read(root/"cache/menu/native-options/system.elf"),resident=read(root/"cache/menu/native-options/resident.module"),frames=read(root/"cache/menu/native-options/upper-frames.bin");
 const std::vector<uint8_t> factory(resident.begin()+0xd010,resident.begin()+0x10010);
 auto rejects=[&](auto run){try{run();}catch(const std::runtime_error&){return;}throw std::runtime_error("Missing or altered Upper fixed frames accepted");};
 rejects([&]{OriginalGoldMenu bad(module,elf,factory,resident,&upperMenuDefinition());});
 auto damaged=frames;damaged[0]^=1;rejects([&]{OriginalGoldMenu bad(module,elf,factory,resident,&upperMenuDefinition(),damaged);});
 for(unsigned route=0;route<9;++route){
  OriginalGoldMenu m(module,elf,factory,resident,&upperMenuDefinition(),frames);m.enableAllOptions();
  m.sound=[](uint32_t){};m.soundSettings=[](uint32_t,uint32_t,uint32_t){};m.soundTest=[](int){};m.vibration=[](unsigned,unsigned,unsigned,unsigned){};
  m.storage=[](bool,std::span<uint8_t>){return true;};
  auto idle=[&]{for(unsigned n=0;n<30;++n)m.frame(0,0,0);};auto press=[&](unsigned p,unsigned c=0){m.frame(0,p,c);m.frame(0,0,0);};
  idle();need(m.texts.size()==10,"Upper original all-access root differs");
#ifdef ORIGINAL_MENU_VIDEO
  if(route==0)capture(m,"Upper_Original_Root");
#endif
for(unsigned n=0;n<route;++n)press(4);press(0,0x10);idle();
  std::cout<<"UPPER_ORIGINAL_ROUTE route="<<route<<" texts="<<m.texts.size()<<" state=";for(auto v:m.state())std::cout<<unsigned(v)<<',';std::cout<<std::endl;
#ifdef ORIGINAL_MENU_VIDEO
  if(route!=8)capture(m,"Upper_Original_Menu_"+std::to_string(route));
#endif
  if(route==0){const auto before=m.saveImage()[0xf5c];press(1);need(m.saveImage()[0xf5c]==(before+1)%8,"Upper difficulty field differs");}
  if(route==1){
   const auto p1=m.saveImage()[0x50],p2=m.saveImage()[0x58];press(1);
   need(m.saveImage()[0x50]==(p1+1)%18&&m.saveImage()[0x58]==p2,"Upper original P1 profile4 assignment differs");
   m.frame(0,0,0,0,1,0);m.frame(0,0,0);need(m.saveImage()[0x58]==(p2+1)%18,"Upper original P2 profile4 assignment differs");
   m.frame(0,0,0,0,0,0,0x100,0);m.frame(0,0,0);m.frame(0,0,0,0,0,0,0,0x100);m.frame(0,0,0);
   need(m.saveImage()[0xba]==1&&m.saveImage()[0xbb]==1,"Upper own rapid flags differ");
   for(unsigned row=0;row<8;++row){m.frame(0,4,0,0,4,0);m.frame(0,0,0);}m.frame(0,1,0,0,1,0);m.frame(0,0,0);
   need(m.saveImage()[0xa8]==1&&m.saveImage()[0xa9]==1,"Upper own vibration flags differ");
   std::cout<<"UPPER_CONTROLLER_PROFILE4_PASS assignment_offsets=50,58 rapid=BA,BB vibration=A8,A9 both_players=true"<<std::endl;
  }
  if(route==5)need(m.state()[1]==1&&m.state()[2]==4,"Upper own Secret route differs");
  if(route==6){for(unsigned page=0;page<3;++page){need(m.state()[7]==page,"Upper Extra page differs");const auto before=m.saveImage()[0xf66+page];press(1);need(m.saveImage()[0xf66+page]==(before^1),"Upper Extra saved field differs");m.frame(0,0,0,0,0,0,8,0);m.frame(0,0,0);idle();}need(m.state()[7]==0,"Upper Extra page wrap differs");}
  if(route==7){const auto c=m.colorPreviewData();need(c.active&&c.objects.size()>36&&c.palette.size()==96,"Upper own Color preview incomplete");const auto palettes=m.gamePaletteImage();need(palettes.size()==0x8750,"Upper own complete palette range differs");std::ofstream f(out/"Upper_Original_Imported_Palettes.bin",std::ios::binary);f.write(reinterpret_cast<const char*>(palettes.data()),palettes.size());std::cout<<"UPPER_COLOR_PREVIEW objects="<<c.objects.size()<<" palette="<<c.palette.size()<<" full_palette="<<palettes.size()<<std::endl;
                for(unsigned row=0;row<5;++row)press(4);
                unsigned records=0,characters=0;uint64_t visited=0;
                std::ofstream stream(out/"Upper_All_Original_Previews.bin",std::ios::binary);stream.write("UPNCLR01",8);
                auto put=[&](uint32_t value,unsigned count){for(unsigned n=0;n<count;++n)stream.put(char(value>>(8*n)));};
                for(unsigned ordinal=0;ordinal<64;++ordinal){
                    if(ordinal)for(unsigned row=0;row<5;++row)press(4);
                    const unsigned character=m.colorPreviewData().character;
                    need(character<64&&!(visited&(uint64_t(1)<<character)),"Upper original Color Player cycle repeated before wrapping");
                    visited|=uint64_t(1)<<character;++characters;
                    unsigned samples=0;
                    do{press(1);++samples;need(samples<=16,"Upper original sample cycle is unbounded");}
                    while(m.colorPreviewData().sample!=0);
                    std::cout<<"UPPER_COLOR_CHARACTER character="<<character<<" samples="<<samples<<std::endl;
                    for(unsigned sample=0;sample<samples;++sample){
                        need(m.colorPreviewData().sample==sample,"Upper original Color Sample navigation differs");
                        for(unsigned field=0;field<32;++field){
                            m.frame(0,0,0);const auto packet=m.colorPreviewData();
                            need(packet.active&&packet.objects.size()>36&&packet.palette.size()==96,"Upper original Color packet is incomplete");
                            put(character,1);put(sample,1);put(field,2);put(packet.objects.size(),4);
                            stream.write(reinterpret_cast<const char*>(packet.actor.data()),64);
                            stream.write(reinterpret_cast<const char*>(packet.palette.data()),packet.palette.size());
                            stream.write(reinterpret_cast<const char*>(packet.objects.data()),packet.objects.size());
                            ++records;
                        }
                        press(1);
                    }
                    need(m.colorPreviewData().sample==0,"Upper Color sample cycle differs across characters");
                    for(unsigned row=0;row<5;++row)press(8);press(1);
                    if(m.colorPreviewData().character==0)break;
                }
                need(m.colorPreviewData().character==0,"Upper original Color Player cycle did not wrap");
                need(bool(stream),"Upper original Color collection write failed");
                std::cout<<"UPPER_ORIGINAL_COLOR_COLLECTION characters="<<characters<<" own_per_character_sample_cycles=true fields=32 records="<<records<<" own_original_inputs=true\n";
  }
 }
 std::cout<<"UPPER_ORIGINAL_NINE_ROUTES_PASS original_controller_navigation=true original_fixed_frame_bank=true own_palette_span=true native_player_entry=false Arrow_default=false\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
