// Private actual native Hyper core/source oracle. No Windows runtime claim.
#include "../src/native_game.h"
#include "../src/hyper_palette_contract183.h"
#include <sodium.h>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
static void need(bool b,const char*s){if(!b)throw std::runtime_error(s);}
static std::vector<uint8_t> read(const std::filesystem::path&p){std::ifstream f(p,std::ios::binary);need(bool(f),"Missing Hyper native fixture");return {std::istreambuf_iterator<char>(f),{}};}
static unsigned u32(const std::vector<uint8_t>&b,unsigned at){return unsigned(b[at])|unsigned(b[at+1])<<8|unsigned(b[at+2])<<16|unsigned(b[at+3])<<24;}
static void seal(std::vector<uint8_t>&b,unsigned version){for(unsigned i=0;i<4;i++){b[8+i]=version>>(8*i);b[12+i]=unsigned(b.size()-80)>>(8*i);}crypto_hash_sha256(b.data()+48,b.data()+80,b.size()-80);}
int main(int argc,char**argv)try{
 if(argc!=3||sodium_init()<0)return 2;const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
 auto assets=std::make_shared<alpha::Assets>(root/"build/runtime/hyper");need(assets->hyper&&assets->hasNativeOptions()&&!assets->hasRecordOverlay(),"Requires own Hyper native menu capability without a foreign record service");
 // The original PS2 helper maps Select0100 to word8000. The original
 // selection task consumes that bit for roulette, then restores Start
 // independently. Exercise the real generated path on both player sides.
 {
  std::ifstream movie(root/"tests/hyper_reference_inputs/21.txt");need(bool(movie),"Missing original Balrog grid movie");
  std::map<unsigned,rhk::net::Pads> events;std::string line;unsigned confirm=0;
  while(std::getline(movie,line)){std::istringstream row(line);unsigned f;uint64_t a,b;if(row>>f>>std::hex>>a>>b){events[f]={a,b};if(!confirm&&(a&0x10)&&(b&0x10))confirm=f;}}
  need(confirm>5,"Missing original Balrog confirmation");
  for(unsigned one=0;one<4;one++)for(unsigned two=0;two<4;two++){
   alpha::NativeGame probe(assets);probe.machine().drawing=false;rhk::net::Pads pads{};
   const std::array<unsigned,2> choices{one,two};
   for(unsigned f=0;f<confirm+12;f++){
    if(auto it=events.find(f);it!=events.end())pads=it->second;
    auto actual=pads;
    if(f>=confirm-5&&f<=confirm+3){actual.p1|=((one&1)?0x400:0)|((one&2)?0x800:0);actual.p2|=((two&1)?0x400:0)|((two&2)?0x800:0);}
    probe.step(actual);auto& board=probe.machine();
    if(f==confirm-1)for(unsigned player=0;player<2;player++){
     const unsigned base=0xff8400+player*0x400;need(bool(board.Read16(base+0x11a)&0x8000)==bool(choices[player]&1),"Original Hyper Start was not independent from Select");
     need(board.Read8(base+0xd3)==((choices[player]&2)?255:0),"Original Hyper Select roulette flag differs from source");
    }
   }
   for(unsigned player=0;player<2;player++)if(!(choices[player]&2))need(probe.machine().Read8(0xff8503+player*0x400)==((choices[player]&1)?37:21),"Fresh normal/EX Balrog selection differs");
   need(!probe.machine().cpu.interpreted&&!probe.machine().soundCpu.interpreted,"Interpreted Hyper controller execution");
  }
  std::cout<<"HYPER_ORIGINAL_CONTROLLER_PASS both_players=true independent_Start_Select_combinations=16 original_Select_roulette_preserved=true original_Start_EX_Balrog_default=true test_guest_RAM_assists=0 interpreted=0/0"<<std::endl;
 }
 alpha::NativeGame game(assets);auto&m=game.machine();
 const auto scalar=read(root/"cache/tests/hyper_scalar_vectors183.bin");need(scalar.size()==12+2400*17&&!std::memcmp(scalar.data(),"HYNSCL01",8)&&u32(scalar,8)==2400,"Hyper scalar vector shape differs");
 for(unsigned row=0;row<2400;row++){
  auto*v=scalar.data()+12+row*17;alpha::HyperOptions value;std::copy_n(v,5,value.values.begin());value.opaqueSelectors={v[5],v[6]};value.secondary=v[7];value.apply(m);
  for(unsigned i=0;i<5;i++)need(m.Read8(value.addresses[i])==v[8+i],"Hyper native scalar differs from original source");
  need(m.Read8(0xff80de)==v[13]&&m.Read8(0xff80a5)==v[14]&&m.Read8(0xff80ba)==1&&m.Read8(0xff8099)==1,"Hyper opaque/derived scalar differs");
 }
 const auto flags=read(root/"cache/tests/hyper_extra_source_vectors183.bin");need(flags.size()==12+4352*4&&!std::memcmp(flags.data(),"HYNFLG01",8)&&u32(flags,8)==4352,"Hyper flag vector shape differs");unsigned flagCases=0;
 for(unsigned row=0;row<4352;row++){
  auto*v=flags.data()+12+row*4;const unsigned reader=v[0],value=v[1],expected=v[2],pc=0x1b28+reader*8,disp=(0xc3ba+reader/6)^1;
  for(unsigned ccr=0;ccr<32;ccr++){
   m.Write8(0xff8000+int16_t(disp),value);auto&c=m.cpu;c.a[5]=0xff8000;c.a[7]=0xff7000;c.flagC=ccr&1;c.flagV=ccr&2;c.flagZ=ccr&4;c.flagN=ccr&8;c.flagX=ccr&16;const auto d=c.d,a=c.a;c.CallGuest(pc);
   need(c.flagZ==!expected&&c.d==d&&c.a==a&&c.flagC==bool(ccr&1)&&c.flagV==bool(ccr&2)&&c.flagN==bool(ccr&8)&&c.flagX==bool(ccr&16),"Hyper Extra native reader/CCR differs");flagCases++;
  }
 }
 const auto extended=read(root/"cache/tests/hyper_extended_vectors183.bin");need(extended.size()==12+128*74&&!std::memcmp(extended.data(),"HYNADD01",8),"Hyper extended vector shape differs");
 for(unsigned row=0;row<128;row++){
  auto*v=extended.data()+12+row*74;alpha::HyperOptions value;std::copy_n(v,32,value.playerSecret.begin());value.playerMasks={uint16_t(v[32]|v[33]<<8),uint16_t(v[34]|v[35]<<8)};value.secretMode=v[36];value.apply(m);
  for(unsigned i=0;i<32;i++)need(m.Read8((0xff437cu+i)^1u)==v[37+i],"Hyper extended original source byte differs");
  need(m.Read16(0xff43b0)==unsigned(v[69]|v[70]<<8)&&m.Read16(0xff43b2)==unsigned(v[71]|v[72]<<8)&&m.Read8(0xff43b5)==v[73],"Hyper extended original mask/mode differs");
 }
 for(unsigned seed=0;seed<1024;seed++){
  alpha::HyperOptions value;for(unsigned i=0;i<5;i++)value.values[i]=(seed*17+i*29)%(value.maximum[i]+1);value.opaqueSelectors={uint8_t(seed*53),uint8_t(seed*73)};value.secondary=seed;
  for(unsigned i=0;i<8;i++)value.secret[i]=uint8_t(seed*53+i*37);for(unsigned i=0;i<3;i++)value.extra[i]=uint8_t(seed*17+i*29);for(unsigned i=0;i<32;i++)value.playerSecret[i]=uint8_t(seed*47+i*19);
  value.playerMasks={uint16_t(seed*541+137),uint16_t(seed*997+17)};value.secretMode=seed%3==0?255:seed%3-1;value.versus={uint8_t(seed&1),uint8_t(seed>>1&1)};
  const auto before=m.ram;value.apply(m);value.applyVersus(m);game.hyperOptions(value);need(game.hyperOptions()==value&&game.options().valid(),"Hyper generic overlay lost typed opaque data");
  for(unsigned i=0;i<before.size();i++){
   bool allowed=i==0x8099||i==0x80ba||i==0x80de||i==0x80a5||i==0x4310||i==0x4311||i==0x43b5||(i>=0x43b0&&i<0x43b4);
   for(auto address:value.addresses)allowed|=i==(address&65535);for(unsigned n=0;n<8;n++)allowed|=i==((0x4372u+n)^1u);for(unsigned n=0;n<3;n++)allowed|=i==((0x43bau+n)^1u);for(unsigned n=0;n<32;n++)allowed|=i==((0x437cu+n)^1u);
   need(allowed||before[i]==m.ram[i],"Hyper settings changed unrelated native RAM");
  }
 }
 std::cout<<"HYPER_NATIVE_DATA_PASS scalar_vectors=2400 flag_CCR_cases="<<flagCases<<" extended_original_vectors=128 settings_cases=1024"<<std::endl;
 alpha::HyperOptions value;value.secret[0]=3;value.secret[4]=128;value.playerSecret[31]=73;value.playerMasks={0x1234,0xabcd};value.secretMode=1;game.hyperOptions(value);game.reset(0);game.machine().drawing=false;
 for(unsigned f=0;f<600;f++)game.step({});need(game.machine().Read8(0xff8099)==1&&game.machine().Read8(0xff80ba)==0,"Hyper natural settings initialization failed");
 for(unsigned i=0;i<32;i++)need(game.machine().Read8((0xff437cu+i)^1u)==value.playerSecret[i],"Hyper natural initialization lost extended data");
 const auto empty=game.save();need(empty[8]==16,"Hyper snapshot version differs");alpha::NativeGame restored(assets);restored.load(empty);need(restored.save()==empty,"Hyper state16 exact restoration differs");
 constexpr size_t ownSettings=14,paletteMetadata=55;auto legacy=empty;legacy.resize(legacy.size()-paletteMetadata);legacy.erase(legacy.end()-ownSettings-1,legacy.end()-1);seal(legacy,6);restored.load(legacy);need(restored.save()==empty&&restored.hyperOptions()==value,"Hyper legacy6 conversion differs");
 const auto original=assets->rom.program;const auto palettes=read(root/"cache/tests/hyper_palette_vectors183.bin");need(palettes.size()==12+8*(0x3000+0x11800)&&!std::memcmp(palettes.data(),"HYPRCOL1",8),"Hyper palette vector shape differs");
 for(unsigned row=0;row<8;row++){const auto at=12+row*(0x3000+0x11800)+0x3000;std::vector<uint8_t> colors(palettes.begin()+at,palettes.begin()+at+0x11800);game.hyperPalettes(colors);for(unsigned i=0;i<colors.size();i++)need(game.machine().Read8(0x12b3a0+i)==colors[i],"Hyper original palette import differs");}
 const auto colored=game.save();restored.load(colored);need(restored.save()==colored,"Hyper palette cold-state restoration differs");restored.reset(0);
 const auto colorAt=12+7*(0x3000+0x11800)+0x3000;for(unsigned i=0;i<0x11800;i++)need(restored.machine().Read8(0x12b3a0+i)==palettes[colorAt+i],"Hyper reset lost original palette data");
 need(assets->rom.program==original&&assets->rom.opcodes==original,"Hyper palette changed shared program/opcodes");restored.load(colored);unsigned rejected=0;
 for(unsigned kind=0;kind<15;kind++){
  auto bad=colored;const size_t paletteHeader=bad.size()-0x11800-paletteMetadata,settingsAt=paletteHeader-1-ownSettings;
  if(kind==0)bad.pop_back();if(kind==1){seal(bad,15);}if(kind==2){bad.back()^=1;}if(kind==3)bad[bad.size()-47]=2;if(kind==4)bad[bad.size()-46]=2;
  if(kind==5)bad[settingsAt]=8;if(kind==6)bad[settingsAt+11]=2;if(kind==7)bad[settingsAt+13]=2;if(kind==8)bad[paletteHeader+8]^=1;if(kind==9)bad[settingsAt-12]=255;if(kind==10)std::fill_n(bad.begin()+paletteHeader,8,0);if(kind==11)bad.back()=2;if(kind==12)bad[paletteHeader-1]=2;if(kind==13)bad[16]^=1;if(kind==14){bad.push_back(0);}
  if(kind!=1&&kind!=2)seal(bad,16);bool caught=false;try{restored.load(bad);}catch(const std::exception&){caught=true;}need(caught&&restored.save()==colored,"Invalid Hyper snapshot changed active game");rejected++;
 }
 std::cout<<"HYPER_NATIVE_STATE_PASS version16=true legacy6=true palette_bytes=71680 palette_source_vectors=8 rejected="<<rejected<<std::endl;
 for(unsigned confirm:{0x10u,0x80u}){
  game.hyperOptions({});game.reset(0);game.machine().drawing=false;
  for(unsigned f=0;f<610;f++){game.step({f>=360&&f<363?0x400u:f>=410&&f<453&&(f-410)%40<3?1u:0,0});need(!game.takeOriginalOptionRequest(),"Hyper OPTION requested before controller selection");if(f%30==0)std::cout<<"HYPER_TITLE_TRACE field="<<f<<" mode="<<game.machine().Read16(0xff8000)<<" cursor="<<unsigned(game.machine().Read8(assets->modeCursor()))<<std::endl;}
  need(game.machine().Read16(0xff8000)==4&&game.machine().Read8(assets->modeCursor())==5,"Hyper controller navigation did not reach OPTION");
  bool requested=false;for(unsigned f=0;f<120&&!requested;f++){game.step({f<3?confirm:0,0});requested=game.takeOriginalOptionRequest();}need(requested,"Hyper original OPTION handoff did not fire");
  const auto waiting=game.save();restored.load(waiting);need(restored.save()==waiting,"Hyper waiting menu state differs");restored.finishOriginalOptions();const auto exiting=restored.save();game.load(exiting);need(game.save()==exiting,"Hyper pending exit state differs");
  bool returned=false;for(unsigned f=0;f<600&&!returned;f++){game.step({});const auto state=game.save();returned=!state[state.size()-46]&&game.machine().Read16(0xff8000)==4&&game.machine().Read8(assets->modeCursor())==5;}
  need(returned&&!game.takeOriginalOptionRequest(),"Hyper original Exit did not return to title OPTION");
 }
 auto&c=game.machine().cpu;c.a[0]=0x5accc0;c.a[5]=0xff8000;const auto pc=c.pc;need(!c.ownHook(c,0x9bd4)&&c.pc==pc&&!game.takeOriginalOptionRequest(),"Hyper STAFF shortcut intercepted as normal OPTION");
 need(!game.machine().cpu.interpreted&&!game.machine().soundCpu.interpreted&&!restored.machine().cpu.interpreted&&!restored.machine().soundCpu.interpreted,"Hyper interpreted instructions");
 std::cout<<"HYPER_NATIVE_PASS scalar_vectors=2400 flag_CCR_cases="<<flagCases<<" extended_vectors=128 native_settings_cases=1024 state16=true legacy6=true palette_bytes=71680 palette_vectors=8 state_rejections="<<rejected<<" original_OPTION_entry_exit=true title_confirm_buttons=2 STAFF_not_intercepted=true interpreted=0/0 private_diagnostic=true Windows_runtime=false\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
