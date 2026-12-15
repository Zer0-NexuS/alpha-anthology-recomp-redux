#pragma once
#include "max_launcher.h"
#include "saturn_game_path.h"
namespace alpha {
/* Separate native process: the Saturn platform owns one active ordered VDP1
 * renderer. The anthology keeps its menu/game state while this host runs. */
class SaturnLauncher {
    SDL_Process* process_=nullptr;
    static std::string utf8(const std::filesystem::path& p){auto s=p.u8string();return {reinterpret_cast<const char*>(s.data()),s.size()};}
public:
    static std::filesystem::path executable(){
        const char* base=SDL_GetBasePath();if(!base)throw std::runtime_error(SDL_GetError());
#ifdef _WIN32
        return std::filesystem::path(reinterpret_cast<const char8_t*>(base))/"AlphaSaturn.exe";
#else
        return std::filesystem::path(reinterpret_cast<const char8_t*>(base))/"AlphaSaturn";
#endif
    }
    static bool componentAvailable(const std::filesystem::path&){return saturn::files::regular(executable());}
    static bool available(const std::filesystem::path& data,const std::filesystem::path& preferences={}){return componentAvailable(data)&&!saturn::files::find(data,preferences).empty();}
    SaturnLauncher()=default;SaturnLauncher(const SaturnLauncher&)=delete;
    ~SaturnLauncher(){stop();}
    bool active()const{return process_!=nullptr;}
    void launch(const std::filesystem::path& data,const std::filesystem::path& preferences,std::span<const std::string> extra={}){
        if(active())throw std::runtime_error("Saturn is already running");
        if(!saturn::files::regular(executable()))throw std::runtime_error("AlphaSaturn.exe is missing. Re-extract the current update.");
        auto game=saturn::files::find(data,preferences);if(game.empty())throw std::runtime_error("Select your Saturn Zero 3 CHD game file first.");
        std::vector<std::string> text{utf8(executable()),"--game",utf8(std::filesystem::absolute(game)),"--preferences",utf8(std::filesystem::absolute(preferences))};
        text.insert(text.end(),extra.begin(),extra.end());std::vector<const char*> args;for(const auto& s:text)args.push_back(s.c_str());args.push_back(nullptr);
        process_=SDL_CreateProcess(args.data(),false);if(!process_)throw std::runtime_error(SDL_GetError());
    }
    std::optional<int> poll(){if(!process_)return {};int status;if(!SDL_WaitProcess(process_,false,&status))return {};SDL_DestroyProcess(process_);process_=nullptr;return status;}
    void stop(){if(process_){SDL_KillProcess(process_,true);int status;SDL_WaitProcess(process_,true,&status);SDL_DestroyProcess(process_);process_=nullptr;}}
};
}
