// Private normal-controller match proof for original saved Color Edit data.
#include "../src/native_game.h"
#include "../src/native_options/original_menu_video.h"
#include "../src/native_options/original_save.h"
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
 auto assets=std::make_shared<alpha::Assets>(root/"build/runtime/alpha2gold");
 const auto image=alpha::native_options::decodeOriginalSave(read(saved));std::vector<uint8_t> colors;
 {
  alpha::native_options::OriginalMenuResources resources(root/"cache/menu/native-options");
  alpha::native_options::OriginalGoldMenu importer(resources.module,resources.elf,image,resources.resident);colors=importer.gamePaletteImage();
 }
 alpha::NativeGame edited(assets),factory(assets);edited.goldPalettes(colors);
 need(edited.machine().cpu.rom[0x2027d0]==colors[0],"Translated native data view did not change");
 need(edited.machine().cpu.opcodes==assets->rom.opcodes.data()&&factory.machine().cpu.rom==assets->rom.program.data(),"Original opcodes/shared source view changed");
 need(std::equal(assets->rom.program.begin(),assets->rom.program.begin()+0x2027d0,edited.machine().cpu.rom)
      &&std::equal(assets->rom.program.begin()+0x2027d0+colors.size(),assets->rom.program.end(),edited.machine().cpu.rom+0x2027d0+colors.size()),"Palette import changed unrelated program data");
 {
  const auto snapshot=edited.save();const size_t tail=snapshot.size()-colors.size()-8-11;
  auto seal=[](std::vector<uint8_t>& bytes,unsigned version){for(unsigned n=0;n<4;n++){bytes[8+n]=version>>(8*n);bytes[12+n]=unsigned(bytes.size()-80)>>(8*n);}crypto_hash_sha256(bytes.data()+48,bytes.data()+80,bytes.size()-80);};
  auto legacy=snapshot;legacy.resize(tail);seal(legacy,6);alpha::NativeGame restored(assets);restored.load(legacy);
  need(restored.machine().cpu.rom==assets->rom.program.data(),"Legacy Gold6 did not restore original data view");
  auto legacy8=snapshot;legacy8.resize(legacy8.size()-11);seal(legacy8,8);restored.load(legacy8);
  need(restored.machine().Read8(0x2027d0)==colors[0],"Legacy Gold8 did not restore its original palette data");
  unsigned rejected=0;
  for(unsigned kind=0;kind<5;kind++){
   auto bad=snapshot;
   if(kind==0){bad.erase(bad.begin()+tail+8+colors.size()-1);const uint64_t size=colors.size()-1;for(unsigned n=0;n<8;n++)bad[tail+n]=size>>(8*n);seal(bad,10);}
   if(kind==1)seal(bad,7);
   if(kind==2){for(unsigned n=0;n<8;n++)bad[tail+n]=0;seal(bad,10);}
   if(kind==3){bad[bad.size()-11]=2;seal(bad,10);}
   if(kind==4){bad[bad.size()-10]=255;seal(bad,10);}
   bool caught=false;try{edited.load(bad);}catch(const std::exception&){caught=true;}
   need(caught&&edited.save()==snapshot,"Malformed color state was not rejected transactionally");rejected++;
  }
  std::cout<<"COLOR_STATE legacy_gold6=true legacy_gold8=true malformed_valid_checksum_states_rejected="<<rejected<<" unchanged_opcode_view=true per_instance_data=true unrelated_source_bytes_exact=true\n";
 }
 std::map<unsigned,rhk::net::Pads> events;std::ifstream input(root/"tests/gold_reference_inputs155/0.txt");std::string line;
 while(std::getline(input,line)){std::istringstream row(line);unsigned n,p1,p2;if(row>>n>>std::hex>>p1>>p2)events[n]={p1,p2};}
 rhk::net::Pads pads{};std::ofstream log(out/"trace.txt");unsigned fight=0,differentPixels=0;bool captured=false;
 for(unsigned field=0;field<2000;field++){
  if(auto i=events.find(field);i!=events.end())pads=i->second;
  edited.machine().drawing=factory.machine().drawing=field>=1000;
  auto a=edited.step(pads),b=factory.step(pads);need(a.audio==b.audio,"Saved colors changed native audio");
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
    const unsigned oldWord=unsigned(assets->rom.program[0x2027d0])<<8|assets->rom.program[0x2027d1];
    const unsigned newWord=unsigned(colors[0])<<8|colors[1];
    need(changes.size()==1&&changes.begin()->first==std::pair<uint32_t,uint32_t>{rgb(oldWord),rgb(newWord)},
         "Match changed pixels outside the one edited original palette pen");
    ppm(out/"Original_Saved_Colors.ppm",m.Picture());ppm(out/"Factory_Colors.ppm",factory.machine().Picture());captured=true;
    auto dump=[&](const char* name,const auto& bytes){std::ofstream f(out/name,std::ios::binary);f.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());};
    dump("RAM.bin",m.ram);dump("VideoRAM.bin",m.videoRam);dump("Objects.bin",m.objectRam);dump("Imported_Palettes.bin",colors);
    std::cout<<"COLOR_MATCH_FRAME field="<<field<<" actor_pixels="<<actorInk<<" different_pixels="<<differentPixels<<" first_words="<<std::hex<<m.Read16(0x90c000)<<','<<factory.machine().Read16(0x90c000)<<std::dec<<'\n';
   }
  }
 }
 need(fight&&captured,"No normal-controller match reached");need(differentPixels>0,"Saved colors did not change actual match pixels");
 need(!edited.machine().cpu.interpreted&&!edited.machine().soundCpu.interpreted&&!factory.machine().cpu.interpreted&&!factory.machine().soundCpu.interpreted,"Interpreted instructions");
 std::cout<<"COLOR_GAMEPLAY_PASS original_controller_script=true fight_fields="<<fight<<" changed_pixels="<<differentPixels<<" audio_exact=true game_RAM_assist=false state_resume=false interpreted=0/0 private_reference=true windows_runtime_verified=false\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
