#pragma once
#include "../third_party/RecompHostKit/include/recomp_hostkit/input.hpp"
#include <atomic>
#include <fstream>
#include <optional>
#include <stdexcept>

namespace alpha::saturn::files {
namespace fs=std::filesystem;
inline std::string utf8(const fs::path& path){auto s=path.u8string();return {reinterpret_cast<const char*>(s.data()),s.size()};}
inline fs::path path(std::string_view text){return fs::path(std::u8string(reinterpret_cast<const char8_t*>(text.data()),text.size()));}
inline bool regular(const fs::path& p){std::error_code error;return !p.empty()&&fs::is_regular_file(p,error);}
inline fs::path data(){const char* base=SDL_GetBasePath();if(!base)throw std::runtime_error(SDL_GetError());return path(base)/"data/saturn";}
inline fs::path preferences(){char* p=SDL_GetPrefPath("NativeRecomp","AlphaAnthology");if(!p)throw std::runtime_error(SDL_GetError());auto result=path(p);SDL_free(p);return result;}
inline fs::path find(const fs::path& data,const fs::path& preferences){
 if(!preferences.empty()){
  std::ifstream input(preferences/"saturn-game.txt",std::ios::binary|std::ios::ate);
  if(input&&input.tellg()>0&&input.tellg()<=32768){std::string text(std::size_t(input.tellg()),'\0');input.seekg(0);input.read(text.data(),text.size());if(input&&text.find_first_of("\r\n")==std::string::npos&&text.find('\0')==std::string::npos){auto selected=path(text);if(selected.is_absolute()&&regular(selected))return selected;}}
 }
 for(const auto& p:{data/"game.chd",data/"Street Fighter Zero 3 (Japan).chd",data.parent_path().parent_path()/"Street Fighter Zero 3 (Japan).chd"})if(regular(p))return p;
 return {};
}
inline void remember(const fs::path& preferences,const fs::path& selected){
 std::ifstream input(selected,std::ios::binary);char header[8]{};input.read(header,sizeof(header));
 if(input.gcount()!=8||std::string_view(header,8)!="MComprHD")throw std::runtime_error("Select the Saturn Street Fighter Zero 3 CHD game file.");
 std::string error;if(!rhk::ui::atomic_write(preferences/"saturn-game.txt",utf8(fs::absolute(selected)),error))throw std::runtime_error(error);
}
struct Choice {std::atomic<bool> done=false;std::string selected,error;};
inline void SDLCALL chosen(void* userdata,const char* const* list,int){
 auto& choice=*static_cast<Choice*>(userdata);
 if(!list)choice.error=SDL_GetError();else if(list[0])choice.selected=list[0];
 choice.done.store(true,std::memory_order_release);
}
inline std::optional<fs::path> choose(SDL_Window* parent,const fs::path& data,const fs::path& preferences){
 Choice choice;static const SDL_DialogFileFilter filters[]{{"Saturn game image","chd"},{"All files","*"}};auto initial=utf8(data);
 SDL_ShowOpenFileDialog(chosen,&choice,parent,filters,2,initial.c_str(),false);
 while(!choice.done.load(std::memory_order_acquire)){SDL_PumpEvents();SDL_Delay(8);}
 if(!choice.error.empty())throw std::runtime_error("Cannot open the Saturn game selector: "+choice.error);
 if(choice.selected.empty())return {};
 auto selected=path(choice.selected);remember(preferences,selected);return selected;
}
}
