// Real file selection/persistence and process-argument contract. The process
// API is deliberately recorded here; actual gameplay is tested separately.
#include "../src/dreamcast_launcher.h"
#include <iostream>
#include <thread>
namespace {std::string base,selected;unsigned dialog=0,checks=0,created=0,destroyed=0,killed=0;bool exited=false;int exitCode=0;std::vector<std::string> arguments;}
extern "C" const char* SDL_GetBasePath(){return base.c_str();}
extern "C" SDL_Process* SDL_CreateProcess(const char*const* args,bool){arguments.clear();for(;*args;++args)arguments.emplace_back(*args);++created;exited=false;return reinterpret_cast<SDL_Process*>(std::uintptr_t(1));}
extern "C" bool SDL_WaitProcess(SDL_Process*,bool block,int* code){if(!block&&!exited)return false;*code=exitCode;return true;}
extern "C" void SDL_DestroyProcess(SDL_Process*){++destroyed;}
extern "C" bool SDL_KillProcess(SDL_Process*,bool){++killed;exited=true;return true;}
extern "C" void SDL_ShowOpenFileDialog(SDL_DialogFileCallback callback,void* context,SDL_Window*,const SDL_DialogFileFilter*,int,const char*,bool){std::thread([callback,context]{SDL_Delay(2);const char* files[]{dialog?nullptr:selected.c_str(),nullptr};callback(context,files,0);}).detach();}
void check(bool ok,const char* text){++checks;if(!ok)throw std::runtime_error(text);}
int main(int argc,char** argv)try{
    if(argc!=2||!SDL_Init(SDL_INIT_EVENTS))return 2;namespace f=alpha::dreamcast::files;const auto root=std::filesystem::absolute(argv[1]);auto data=root/"data/dreamcast/zero3ms",prefs=root/"preferences";std::filesystem::create_directories(data);std::filesystem::create_directories(prefs);std::filesystem::create_directories(root/"bin");base=f::utf8(root/"bin")+"/";
    check(!alpha::DreamcastLauncher::componentAvailable(),"Missing component must not launch another game");check(f::find(data,prefs).empty(),"Missing game must require first-run selection");
    const auto game=root/f::path("chosen games/零3 '$.chd");std::filesystem::create_directories(game.parent_path());{std::ofstream s(game,std::ios::binary);std::array<unsigned char,124> header{};std::copy_n("MComprHD",8,header.begin());header[11]=124;header[15]=5;constexpr unsigned char sha[]{0xdb,0xee,0x3a,0xf3,0x44,0xcc,0xb8,0x9e,0x30,0xcf,0xdb,0xf6,0x58,0x80,0x79,0xd9,0x14,0x95,0xf6,0xe7};std::copy_n(sha,20,header.begin()+64);s.write(reinterpret_cast<const char*>(header.data()),header.size());}
    check(f::candidate(game),"Original logical disc identity must be recognized");auto other=root/"other.chd";std::filesystem::copy_file(game,other);{std::fstream f(other,std::ios::in|std::ios::out|std::ios::binary);f.seekp(64);f.put(0);}check(!f::candidate(other),"Another Dreamcast game must be rejected");std::filesystem::remove(other);
    selected=f::utf8(game);auto picked=f::choose(nullptr,data,prefs);check(picked&&*picked==game,"Selection must retain complete Unicode path");check(f::find(data,prefs)==game,"Cold start must retain external source");
    dialog=1;check(!f::choose(nullptr,data,prefs),"Cancel must not start a game");check(f::find(data,prefs)==game,"Cancel must preserve remembered source");
    auto bios=root/"dreamcast_boot.bin";{std::ofstream s(bios,std::ios::binary);s.seekp(2097151);s.put(0);}bool rejected=false;try{f::remember(prefs,bios);}catch(...){rejected=true;}check(rejected&&f::find(data,prefs)==game,"A BIOS cannot become the game selection");
    {std::ofstream s(alpha::DreamcastLauncher::executable());s<<"argument-test fixture";}
    check(alpha::DreamcastLauncher::componentAvailable(),"Installed native component must be discovered");
    std::array<std::string,2> extra{"--frames","6000"};alpha::DreamcastLauncher launcher;launcher.launch(data,prefs,extra);check(launcher.active()&&created==1,"Native process launch must become active");
    check(arguments==std::vector<std::string>{f::utf8(alpha::DreamcastLauncher::executable()),"--game",f::utf8(game),"--preferences",f::utf8(prefs),"--frames","6000"},"Native arguments must be exact and require no BIOS");check(!launcher.poll(),"Running child must preserve active parent state");
    rejected=false;try{launcher.launch(data,prefs);}catch(...){rejected=true;}check(rejected&&created==1,"Duplicate process launch must be rejected");
    exited=true;exitCode=2;auto status=launcher.poll();check(status&&*status==2&&!launcher.active()&&destroyed==1,"Child failure must be reported without substitution");
    launcher.launch(data,prefs);launcher.stop();check(!launcher.active()&&killed==1&&destroyed==2,"Parent exit must close its native child");
    std::filesystem::remove(game);check(f::find(data,prefs).empty(),"Removing source must require game selection again");rejected=false;try{launcher.launch(data,prefs);}catch(...){rejected=true;}check(rejected&&created==2,"Removed game must prevent launch");
    SDL_Quit();std::cout<<"{\"passed\":true,\"checks\":"<<checks<<",\"unicode_selection\":true,\"cold_source_persistence\":true,\"process_argument_contract\":true,\"actual_gameplay_tested_here\":false}\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
