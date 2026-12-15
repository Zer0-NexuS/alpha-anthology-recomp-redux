#pragma once
#include "naomi_game_path.h"
#include <span>
#include "../third_party/RecompHostKit/include/recomp_hostkit/menu.hpp"
namespace alpha {
inline rhk::ui::Page publicityVersionsPage(std::function<void(bool)> launch){
    rhk::ui::Page p;p.title="(Capcom Power System Changer)";p.description="STREET FIGHTER ALPHA: WARRIORS' DREAMS / STREET FIGHTER ZERO";
    rhk::ui::Row usa;usa.id="usa";usa.label="USA (Capcom Power System Changer)";usa.activate=[launch]{launch(false);};
    rhk::ui::Row japan;japan.id="japan";japan.label="JAPAN - STREET FIGHTER ZERO";japan.activate=[launch]{launch(true);};
    p.rows={std::move(usa),std::move(japan)};return p;
}
class PublicityLauncher {
    SDL_Process* process_=nullptr;
public:
    static std::filesystem::path executable(){auto* base=SDL_GetBasePath();if(!base)throw std::runtime_error(SDL_GetError());
#ifdef _WIN32
        return naomi::files::path(base)/"AlphaPublicity.exe";
#else
        return naomi::files::path(base)/"AlphaPublicity";
#endif
    }
    static bool available(){return naomi::files::regular(executable());}
    static bool candidate(const std::filesystem::path& p){
        std::ifstream f(p,std::ios::binary|std::ios::ate);if(!f||f.tellg()<22||f.tellg()>32*1024*1024)return false;
        f.seekg(0);char header[4]{};f.read(header,4);return std::string_view(header,4)==std::string_view("PK\3\4",4);
    }
    static std::filesystem::path find(const std::filesystem::path& root,const std::filesystem::path& prefs){
        std::ifstream f(prefs/"publicity-game.txt",std::ios::binary);std::string s((std::istreambuf_iterator<char>(f)),{});
        if(s.size()<=32768&&s.find_first_of("\r\n\0",0,3)==std::string::npos){auto p=naomi::files::path(s);if(p.is_absolute()&&candidate(p))return p;}
        for(auto p:{root/"publicity/sfzch.zip",root/"sfzch.zip",root.parent_path()/"sfzch.zip",root.parent_path()/"game/sfzch.zip",root.parent_path()/"games/sfzch.zip"})if(candidate(p))return p;
        return{};
    }
    static bool choose(SDL_Window* window,const std::filesystem::path& root,const std::filesystem::path& prefs){
        naomi::files::Choice c;constexpr SDL_DialogFileFilter filter[]{{"Capcom Power System Changer game archive (sfzch.zip)","zip"}};
        auto initial=naomi::files::utf8(root);SDL_ShowOpenFileDialog(naomi::files::chosen,&c,window,filter,1,initial.c_str(),false);
        while(!c.done.load(std::memory_order_acquire)){SDL_PumpEvents();SDL_Delay(8);}
        if(!c.error.empty())throw std::runtime_error(c.error);if(c.selected.empty())return false;
        auto p=naomi::files::path(c.selected);if(!candidate(p))throw std::runtime_error("Select your sfzch.zip Capcom Power System Changer game archive");
        std::string error;if(!rhk::ui::atomic_write(prefs/"publicity-game.txt",naomi::files::utf8(std::filesystem::absolute(p)),error))throw std::runtime_error(error);return true;
    }
    ~PublicityLauncher(){stop();}
    bool active()const{return process_!=nullptr;}
    void launch(const std::filesystem::path& game,const std::filesystem::path& prefs,bool japan){
        if(active())throw std::runtime_error("Capcom Power System Changer is already running");
        if(!available())throw std::runtime_error("Capcom Power System Changer component is missing. Re-extract the current beta build.");
        if(!candidate(game))throw std::runtime_error("Capcom Power System Changer game file is missing");
        std::array<std::string,7>s{naomi::files::utf8(executable()),"--game",naomi::files::utf8(std::filesystem::absolute(game)),"--preferences",naomi::files::utf8(std::filesystem::absolute(prefs)),"--region",japan?"japan":"usa"};
        std::vector<const char*> args;for(auto& a:s)args.push_back(a.c_str());args.push_back(nullptr);
        process_=SDL_CreateProcess(args.data(),false);if(!process_)throw std::runtime_error(SDL_GetError());
    }
    std::optional<int> poll(){if(!process_)return{};int status;if(!SDL_WaitProcess(process_,false,&status))return{};SDL_DestroyProcess(process_);process_=nullptr;return status;}
    void stop(){if(process_){SDL_KillProcess(process_,true);int status;SDL_WaitProcess(process_,true,&status);SDL_DestroyProcess(process_);process_=nullptr;}}
};
}
