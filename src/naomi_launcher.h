#pragma once
#include "naomi_game_path.h"
#include <span>
namespace alpha {
class NaomiLauncher {
    SDL_Process* process_=nullptr;
public:
    static std::filesystem::path executable(){const char* base=SDL_GetBasePath();if(!base)throw std::runtime_error(SDL_GetError());
#ifdef _WIN32
        return naomi::files::path(base)/"AlphaNaomi.exe";
#else
        return naomi::files::path(base)/"AlphaNaomi";
#endif
    }
    static bool componentAvailable(){return naomi::files::regular(executable());}
    static std::vector<std::string> arguments(const std::filesystem::path& data,const std::filesystem::path& prefs,std::span<const std::string> extra={}){
        if(!componentAvailable())throw std::runtime_error("NAOMI component is missing. Re-extract the current beta build.");
        auto game=naomi::files::find(data,prefs);if(game.empty())throw std::runtime_error("Select your NAOMI Zero 3 Upper game file first.");
        std::vector<std::string> args{naomi::files::utf8(executable()),"--game",naomi::files::utf8(std::filesystem::absolute(game)),"--preferences",naomi::files::utf8(std::filesystem::absolute(prefs))};args.insert(args.end(),extra.begin(),extra.end());return args;
    }
    NaomiLauncher()=default;NaomiLauncher(const NaomiLauncher&)=delete;~NaomiLauncher(){stop();}
    Uint32 processId()const{
        return process_?Uint32(SDL_GetNumberProperty(SDL_GetProcessProperties(process_),SDL_PROP_PROCESS_PID_NUMBER,0)):0;
    }
    bool active()const{return process_!=nullptr;}
    void launch(const std::filesystem::path& data,const std::filesystem::path& prefs,std::span<const std::string> extra={}){
        if(active())throw std::runtime_error("NAOMI is already running");auto text=arguments(data,prefs,extra);std::vector<const char*> args;for(const auto& s:text)args.push_back(s.c_str());args.push_back(nullptr);process_=SDL_CreateProcess(args.data(),false);if(!process_)throw std::runtime_error(SDL_GetError());
    }
    std::optional<int> poll(){if(!process_)return{};int status;if(!SDL_WaitProcess(process_,false,&status))return{};SDL_DestroyProcess(process_);process_=nullptr;return status;}
    void stop(){if(process_){SDL_KillProcess(process_,true);int status;SDL_WaitProcess(process_,true,&status);SDL_DestroyProcess(process_);process_=nullptr;}}
};
}
