// Private normal-controller match proof for original saved Color Edit data.
#include "../src/native_game.h"
#include "../src/native_options/original_menu_video.h"
#include "../src/native_options/original_save.h"
#include "native_options/original_alpha.h"
#include <sodium.h>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <cstring>
static std::vector<uint8_t> read(const std::filesystem::path&p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error(p.string());return {std::istreambuf_iterator<char>(f),{}};}
static void need(bool ok,const char*why){if(!ok)throw std::runtime_error(why);}
static void ppm(const std::filesystem::path&p,const uint32_t*b){std::ofstream f(p,std::ios::binary);f<<"P6\n384 224\n255\n";for(unsigned n=0;n<384*224;n++){char c[]={char(b[n]),char(b[n]>>8),char(b[n]>>16)};f.write(c,3);}}
int main(int argc,char**argv)try{
 if(argc!=4||sodium_init()<0)return 2;const std::filesystem::path root=argv[1],saved=argv[2],out=argv[3];std::filesystem::create_directories(out);
 auto assets=std::make_shared<alpha::Assets>(root/"build/runtime/alpha");
 const auto image=alpha::native_options::decodeOriginalSave(read(saved));std::vector<uint8_t> colors;
 {
  alpha::native_options::OriginalMenuResources resources(root/"cache/menu/native-options",alpha::native_options::OriginalMenuTitle::Alpha);
  alpha::native_options::OriginalGoldMenu importer(resources.module,resources.elf,image,resources.resident,&alpha::native_options::alphaMenuDefinition());colors=importer.gamePaletteImage();
 }
 alpha::NativeGame edited(assets),factory(assets),cps1(assets);edited.alphaPalettes(colors);
 alpha::AlphaOptions cps1Options;cps1Options.bgmVersion=1;cps1.alphaOptions(cps1Options);cps1.reset(0);
 std::vector<int16_t> cps2Pcm,cps1Pcm;unsigned differentAudioFields=0;
 need(edited.machine().cpu.rom[0xfcd10]==colors[0],"Translated native data view did not change");
 need(edited.machine().cpu.opcodes==assets->rom.opcodes.data()&&factory.machine().cpu.rom==assets->rom.program.data(),"Original opcodes/shared source view changed");
 need(std::equal(assets->rom.program.begin(),assets->rom.program.begin()+0xfcd10,edited.machine().cpu.rom)
      &&std::equal(assets->rom.program.begin()+0xfcd10+colors.size(),assets->rom.program.end(),edited.machine().cpu.rom+0xfcd10+colors.size()),"Palette import changed unrelated program data");
 std::map<unsigned,rhk::net::Pads> events;std::ifstream input(root/"tests/alpha_match_inputs.txt");std::string line;
 while(std::getline(input,line)){std::istringstream row(line);unsigned n,p1,p2;if(row>>n>>std::hex>>p1>>p2)events[n]={p1,p2};}
 rhk::net::Pads pads{};std::ofstream log(out/"trace.txt");unsigned fight=0,differentPixels=0;bool captured=false;
 for(unsigned field=0;field<2000;field++){
  if(auto i=events.find(field);i!=events.end())pads=i->second;
  edited.machine().drawing=factory.machine().drawing=field>=1000;cps1.machine().drawing=false;
  auto a=edited.step(pads),b=factory.step(pads),c=cps1.step(pads);need(a.audio==b.audio,"Saved colors changed native audio");
  if(field>=1000){cps2Pcm.insert(cps2Pcm.end(),b.audio.begin(),b.audio.end());cps1Pcm.insert(cps1Pcm.end(),c.audio.begin(),c.audio.end());if(b.audio!=c.audio)++differentAudioFields;}
  auto&m=edited.machine();
  if(field%100==0)log<<field<<' '<<m.Read16(0xff8000)<<' '<<m.Read16(0xff8004)<<' '<<m.Read16(0xff8008)<<' '<<std::hex<<m.cpsA[5]<<' '<<m.Read16(0x90c000)<<' '<<m.Read16(0x90c400)<<std::dec<<'\n';
  if(m.Read16(0xff8000)==2&&m.Read16(0xff8004)==4&&m.Read16(0xff8008)==4){
   fight++;if(field>=1700&&!captured){
    auto& video=m.video;const auto mask=video.layerMask;const auto marked=video.markObjects;video.layerMask=1;video.markObjects=true;
    unsigned actorInk=0;std::array<uint32_t,384> row{};
    for(unsigned y=0;y<224;y++){video.RenderLine(y,row.data());for(auto pixel:row)if(pixel&0x80000000)actorInk++;}
    video.layerMask=mask;video.markObjects=marked;
    need(actorInk>=128,"Match capture has no visible actors");
    std::map<std::pair<uint32_t,uint32_t>,unsigned> changes;
    for(unsigned n=0;n<384*224;n++)if((m.Picture()[n]&0xffffff)!=(factory.machine().Picture()[n]&0xffffff)){
     differentPixels++;changes[{factory.machine().Picture()[n]&0xffffff,m.Picture()[n]&0xffffff}]++;
    }
    for(auto [pair,count]:changes)std::cout<<"COLOR_PIXEL_CHANGE old="<<std::hex<<pair.first<<" new="<<pair.second<<std::dec<<" pixels="<<count<<'\n';
    auto rgb=[](unsigned word){return (word>>8&15)*17u|((word>>4&15)*17u)<<8|((word&15)*17u)<<16;};
    const unsigned oldWord=unsigned(assets->rom.program[0xfcd10])<<8|assets->rom.program[0xfcd11];
    const unsigned newWord=unsigned(colors[0])<<8|colors[1];
    need(changes.size()==1&&changes.begin()->first==std::pair<uint32_t,uint32_t>{rgb(oldWord),rgb(newWord)},
         "Match changed pixels outside the one edited original palette pen");
    ppm(out/"Original_Saved_Colors.ppm",m.Picture());ppm(out/"Factory_Colors.ppm",factory.machine().Picture());captured=true;
    auto dump=[&](const char* name,const auto& bytes){std::ofstream f(out/name,std::ios::binary);f.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());};
    dump("RAM.bin",m.ram);dump("VideoRAM.bin",m.videoRam);dump("Objects.bin",m.objectRam);dump("Imported_Palettes.bin",colors);
    std::cout<<"ALPHA_COLOR_MATCH_FRAME field="<<field<<" actor_pixels="<<actorInk<<" different_pixels="<<differentPixels<<" first_words="<<std::hex<<m.Read16(0x90c000)<<','<<factory.machine().Read16(0x90c000)<<std::dec<<'\n';
   }
  }
 }
 need(fight&&captured,"No normal-controller match reached");
 need(factory.machine().Read8(0xff81cf)==0&&cps1.machine().Read8(0xff81cf)==1,"Original BGM choices lost during match initialization");
 need(differentAudioFields&&std::any_of(cps2Pcm.begin(),cps2Pcm.end(),[](auto v){return v!=0;})&&std::any_of(cps1Pcm.begin(),cps1Pcm.end(),[](auto v){return v!=0;}),"Both original BGM choices must produce distinct native PCM");
 auto pcm=[&](const char* name,const auto& data){std::ofstream f(out/name,std::ios::binary);f.write(reinterpret_cast<const char*>(data.data()),data.size()*sizeof(int16_t));need(bool(f),"BGM PCM write failed");};pcm("CPS2_Match.pcm",cps2Pcm);pcm("CPS1_Match.pcm",cps1Pcm);
 std::cout<<"ALPHA_NATIVE_BGM_MATCH distinct_audio_fields="<<differentAudioFields<<" cps2_samples="<<cps2Pcm.size()<<" cps1_samples="<<cps1Pcm.size()<<" actual_chip_PCM=true native_option_flags=0,1\n";need(differentPixels>0,"Saved colors did not change actual match pixels");
 need(!edited.machine().cpu.interpreted&&!edited.machine().soundCpu.interpreted&&!factory.machine().cpu.interpreted&&!factory.machine().soundCpu.interpreted&&!cps1.machine().cpu.interpreted&&!cps1.machine().soundCpu.interpreted,"Interpreted instructions");
 std::cout<<"ALPHA_COLOR_GAMEPLAY_PASS original_controller_script=true fight_fields="<<fight<<" changed_pixels="<<differentPixels<<" audio_exact=true game_RAM_assist=false state_resume=false interpreted=0/0 private_reference=true windows_runtime_verified=false\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
