#pragma once
#include "../third_party/RecompHostKit/include/recomp_hostkit/input.hpp"
#include <atomic>
#include <fstream>
#include <optional>
#include <stdexcept>
namespace alpha::naomi::files {
namespace fs=std::filesystem;
inline std::string utf8(const fs::path& p){auto s=p.u8string();return {reinterpret_cast<const char*>(s.data()),s.size()};}
inline fs::path path(std::string_view s){return fs::path(std::u8string(reinterpret_cast<const char8_t*>(s.data()),s.size()));}
inline bool regular(const fs::path& p){std::error_code e;return !p.empty()&&fs::is_regular_file(p,e);}
inline bool candidate(const fs::path& p){
    if(!regular(p))return false;std::ifstream f(p,std::ios::binary|std::ios::ate);if(!f||f.tellg()!=180355072)return false;f.seekg(0);char header[16]{};f.read(header,16);return f&&std::string_view(header,16)=="NAOMI           ";
}
inline fs::path find(const fs::path& data,const fs::path& prefs){
    std::ifstream f(prefs/"naomi-upper-game.txt",std::ios::binary|std::ios::ate);
    if(f&&f.tellg()>0&&f.tellg()<=32768){std::string s(std::size_t(f.tellg()),'\0');f.seekg(0);f.read(s.data(),s.size());if(f&&s.find_first_of("\r\n")==std::string::npos&&s.find('\0')==std::string::npos){auto p=path(s);if(p.is_absolute()&&candidate(p))return p;}}
    for(const auto& p:{data/"sfz3ugd.bin",data/"game.bin",data.parent_path().parent_path().parent_path()/"sfz3ugd.bin"})if(candidate(p))return p;return{};
}
inline void remember(const fs::path& prefs,const fs::path& selected){
    if(!candidate(selected))throw std::runtime_error("Select the NAOMI Zero 3 Upper game file. A BIOS file is not needed.");
    std::string error;if(!rhk::ui::atomic_write(prefs/"naomi-upper-game.txt",utf8(fs::absolute(selected)),error))throw std::runtime_error(error);
}
struct Choice {std::atomic<bool> done=false;std::string selected,error;};
inline void SDLCALL chosen(void* opaque,const char* const* list,int){auto& c=*static_cast<Choice*>(opaque);if(!list)c.error=SDL_GetError();else if(list[0])c.selected=list[0];c.done.store(true,std::memory_order_release);}
inline std::optional<fs::path> choose(SDL_Window* parent,const fs::path& data,const fs::path& prefs){
    Choice c;constexpr SDL_DialogFileFilter filters[]{{"NAOMI Zero 3 Upper game","bin;dat"},{"All files","*"}};auto initial=utf8(data);SDL_ShowOpenFileDialog(chosen,&c,parent,filters,2,initial.c_str(),false);
    while(!c.done.load(std::memory_order_acquire)){SDL_PumpEvents();SDL_Delay(8);}if(!c.error.empty())throw std::runtime_error("Cannot open NAOMI game selection: "+c.error);if(c.selected.empty())return{};auto selected=path(c.selected);remember(prefs,selected);return selected;
}
}
