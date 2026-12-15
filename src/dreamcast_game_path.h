#pragma once
#include "../third_party/RecompHostKit/include/recomp_hostkit/input.hpp"
#include <atomic>
#include <array>
#include <algorithm>
#include <fstream>
#include <optional>
#include <stdexcept>
namespace alpha::dreamcast::files {
namespace fs=std::filesystem;
inline std::string utf8(const fs::path& p){auto s=p.u8string();return {reinterpret_cast<const char*>(s.data()),s.size()};}
inline fs::path path(std::string_view s){return fs::path(std::u8string(reinterpret_cast<const char8_t*>(s.data()),s.size()));}
inline bool regular(const fs::path& p){std::error_code e;return !p.empty()&&fs::is_regular_file(p,e);}
inline bool candidate(const fs::path& p){
    if(!regular(p))return false;std::ifstream f(p,std::ios::binary);std::array<unsigned char,124> h{};f.read(reinterpret_cast<char*>(h.data()),h.size());
    constexpr std::array<unsigned char,20> identity{0xdb,0xee,0x3a,0xf3,0x44,0xcc,0xb8,0x9e,0x30,0xcf,0xdb,0xf6,0x58,0x80,0x79,0xd9,0x14,0x95,0xf6,0xe7};
    return f&&std::string_view(reinterpret_cast<const char*>(h.data()),8)=="MComprHD"&&h[8]==0&&h[9]==0&&h[10]==0&&h[11]==124&&h[12]==0&&h[13]==0&&h[14]==0&&h[15]==5&&std::equal(identity.begin(),identity.end(),h.begin()+64);
}
inline fs::path find(const fs::path& data,const fs::path& prefs){
    std::ifstream f(prefs/"dreamcast-matching-game.txt",std::ios::binary|std::ios::ate);
    if(f&&f.tellg()>0&&f.tellg()<=32768){std::string s(std::size_t(f.tellg()),'\0');f.seekg(0);f.read(s.data(),s.size());if(f&&s.find_first_of("\r\n")==std::string::npos&&s.find('\0')==std::string::npos){auto p=path(s);if(p.is_absolute()&&candidate(p))return p;}}
    for(const auto& folder:{data,data.parent_path().parent_path().parent_path()}){std::error_code error;if(!fs::is_directory(folder,error))continue;for(const auto& entry:fs::directory_iterator(folder,error))if(candidate(entry.path()))return entry.path();}return{};
}
inline void remember(const fs::path& prefs,const fs::path& selected){
    if(!candidate(selected))throw std::runtime_error("Select the Dreamcast Zero 3 for Matching Service v1.002 CHD. A BIOS file is not needed.");
    std::string error;if(!rhk::ui::atomic_write(prefs/"dreamcast-matching-game.txt",utf8(fs::absolute(selected)),error))throw std::runtime_error(error);
}
struct Choice {std::atomic<bool> done=false;std::string selected,error;};
inline void SDLCALL chosen(void* opaque,const char* const* list,int){auto& c=*static_cast<Choice*>(opaque);if(!list)c.error=SDL_GetError();else if(list[0])c.selected=list[0];c.done.store(true,std::memory_order_release);}
inline std::optional<fs::path> choose(SDL_Window* parent,const fs::path& data,const fs::path& prefs){
    Choice c;constexpr SDL_DialogFileFilter filters[]{{"Dreamcast Zero 3 for Matching Service","chd"},{"All files","*"}};auto initial=utf8(data);SDL_ShowOpenFileDialog(chosen,&c,parent,filters,2,initial.c_str(),false);
    while(!c.done.load(std::memory_order_acquire)){SDL_PumpEvents();SDL_Delay(8);}if(!c.error.empty())throw std::runtime_error("Cannot open Dreamcast game selection: "+c.error);if(c.selected.empty())return{};auto selected=path(c.selected);remember(prefs,selected);return selected;
}
}
