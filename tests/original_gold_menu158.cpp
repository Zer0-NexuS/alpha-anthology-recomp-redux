// Executes the original OPTION task and its original drawing callback.
// Private service fixture, not title-screen/player integration acceptance.
#include "native_options/original_gold_menu.h"
#include <fstream>
#include <iostream>
#include <filesystem>
using alpha::native_options::OriginalGoldMenu;
static std::vector<uint8_t> file(const char*p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("Original fixture missing");return {(std::istreambuf_iterator<char>(f)),{}};}
static void capture(const OriginalGoldMenu&m,const std::filesystem::path&p){
 std::ofstream out(p);out<<"{\"original_task\":\"4B4330\",\"original_callback\":true,\"player_integration\":false,\"commands\":[";
 bool first=true;for(const auto&t:m.texts){if(!first)out<<',';first=false;out<<"{\"source\":"<<t.source<<",\"color\":"<<t.color<<",\"x\":"<<t.x<<",\"y\":"<<t.y<<",\"width\":"<<t.width<<",\"height\":"<<t.height<<",\"sjis\":[";bool b=true;for(auto v:t.shiftJis){if(!b)out<<',';b=false;out<<unsigned(v);}out<<"]}";}out<<"]}\n";
}
int main(int argc,char**argv)try{
 if(argc!=4)return 2;auto module=file(argv[1]),elf=file(argv[2]);std::vector<uint8_t> save(0x3000);
 OriginalGoldMenu m(module,elf,save);unsigned sounds=0;m.sound=[&](uint32_t){++sounds;};
 const std::filesystem::path folder=argv[3];std::filesystem::create_directories(folder);
 for(unsigned frame=0;frame<30;++frame)m.frame(0,0,0);
 if(m.texts.size()!=7)throw std::runtime_error("Original OPTION root drawing differs");
 capture(m,folder/"Original_Root_Commands.json");
 m.frame(0,0,0x10);for(unsigned frame=0;frame<30;++frame)m.frame(0,0,0);
 capture(m,folder/"Original_Game_Commands.json");
 if(m.texts.size()<10)throw std::runtime_error("Original GAME OPTION drawing incomplete");
 auto before=m.saveImage()[0x1cac];m.frame(0,1,0);m.frame(0,0,0);
 if(m.saveImage()[0x1cac]!=before+1)throw std::runtime_error("Original difficulty input did not change original save byte");
 capture(m,folder/"Original_Changed_Commands.json");
 std::cout<<"ORIGINAL_MENU_SERVICE_FIXTURE root_texts=7 game_texts="<<m.texts.size()<<" original_input_changed_original_save_byte=true sound_requests_recorded="<<sounds<<" title_path_not_yet_connected=true\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
