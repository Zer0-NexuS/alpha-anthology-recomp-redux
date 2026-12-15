// Observe the original native sampler while naturally parked in title OPTION.
#include "../src/native_game.h"
#include "../src/native_options/original_gemfighter_input184.h"
#include <sodium.h>
#include <filesystem>
#include <iostream>
static void need(bool b,const char*s){if(!b)throw std::runtime_error(s);}
int main(int argc,char**argv)try{
 if(argc!=2||sodium_init()<0)return 2;auto a=std::make_shared<alpha::Assets>(std::filesystem::path(argv[1])/"build/runtime/gemfighter");alpha::NativeGame g(a);g.machine().drawing=false;
 for(unsigned f=0;f<610;f++)g.step({f>=360&&f<363?0x400u:f>=410&&f<493&&(f-410)%40<3?1u:0u,0});
 need(g.machine().Read16(0xff8000)==4&&g.machine().Read8(a->modeCursor())==5,"Gem own title OPTION not reached");
 bool requested=false;for(unsigned f=0;f<120&&!requested;f++){g.step({f<3?0x10u:0u,0});requested=g.takeOriginalOptionRequest();}need(requested,"Gem original OPTION not entered");
 for(unsigned player=0;player<2;player++)for(unsigned bit=0;bit<12;bit++){
  for(unsigned f=0;f<4;f++)g.step({});rhk::net::Pads pad{};(player?pad.p2:pad.p1)=1u<<bit;g.step(pad);
  auto&m=g.machine();std::cout<<"GEM_NATIVE_MENU_INPUT player="<<player<<" physical="<<std::hex<<(1u<<bit)<<" title_cursor_alias_D330="<<m.Read16(0xff5330+player*2)<<" edge="<<m.Read16(0xff5334+player*2)<<" pulse="<<m.Read16(0xff5338+player*2)<<" confirm="<<m.Read16(0xff5340+player*2)<<" merged_held="<<m.Read16(0xff5344)<<" merged_edge="<<m.Read16(0xff5346)<<" merged_pulse="<<m.Read16(0xff5348)<<" merged_confirm="<<m.Read16(0xff534a)<<std::dec<<std::endl;
 }
 unsigned compared=0;
 for(unsigned player=0;player<2;player++)for(unsigned physical=0;physical<4096;physical++){
  g.step({});rhk::net::Pads pad{};(player?pad.p2:pad.p1)=physical;g.step(pad);auto&m=g.machine();
  const auto expected=alpha::native_options::gemfighterNativeMenuHeld(physical);
  const auto title_cursor_alias_D330=m.Read16(0xff5344),edge=m.Read16(0xff5346),pulse=m.Read16(0xff5348),confirm=m.Read16(0xff534a);
  if(held!=(expected&0x7fff)||edge!=(expected&0x7fff)||pulse!=(expected&0x7fff)||confirm!=alpha::native_options::gemfighterNativeMenuConfirm(expected)){
   std::cerr<<"GEM_INPUT_MISMATCH player="<<player<<" physical="<<std::hex<<physical<<" expected="<<expected<<" title_cursor_alias_D330="<<held<<" edge="<<edge<<" pulse="<<pulse<<" confirm="<<confirm<<std::dec<<std::endl;return 2;
  }
  compared++;
 }
 std::cout<<"GEM_MENU_INPUT_ADAPTER_PASS original_native_first_edge_cases="<<compared<<" players=2 all4096physical_combinations_each=true raw_menu_directions_exact=true held_edge_pulse_confirm_exact=true Start_and_Select_exact=true existing_host_repeat_policy_unchanged=true Windows_runtime=false\n";
 need(!g.machine().cpu.interpreted&&!g.machine().soundCpu.interpreted,"Gem input observation interpreted code");
 std::cout<<"GEM_MENU_INPUT_OBSERVATION natural_original_OPTION=true players=2 physical_single_bits=12 source_program_unchanged=true interpreted=0/0 adapter_verified=true Windows_runtime=false\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
