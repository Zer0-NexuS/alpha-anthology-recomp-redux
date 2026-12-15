#pragma once
#include <SDL3/SDL.h>
#include <filesystem>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace alpha {
class MaxLauncher {
    SDL_Process *process_=nullptr;
    static std::string utf8(const std::filesystem::path &p){auto s=p.u8string();return {reinterpret_cast<const char *>(s.data()),s.size()};}
public:
    enum class Edition { Alpha3, Hyper };
    static std::filesystem::path executable(Edition edition = Edition::Alpha3){
        const char *base=SDL_GetBasePath();if(!base)throw std::runtime_error(SDL_GetError());
#ifdef _WIN32
        return std::filesystem::path(reinterpret_cast<const char8_t *>(base))/(edition == Edition::Hyper ? "AlphaHyperMax.exe" : "AlphaMax.exe");
#else
        return std::filesystem::path(reinterpret_cast<const char8_t *>(base))/(edition == Edition::Hyper ? "AlphaHyperMax" : "AlphaMax");
#endif
    }
    static bool available(const std::filesystem::path &data, Edition edition = Edition::Alpha3){
        std::error_code ec;
        if (!std::filesystem::is_regular_file(executable(edition), ec)) return false;
        if (edition == Edition::Hyper) return std::filesystem::is_directory(data, ec);
        return std::filesystem::is_regular_file(data/"image.bin",ec)&&
            std::filesystem::is_regular_file(data/"files/flash/font/jpn0.pgf",ec);
    }
    MaxLauncher()=default;MaxLauncher(const MaxLauncher &)=delete;MaxLauncher &operator=(const MaxLauncher &)=delete;
    ~MaxLauncher(){stop();}
    bool active()const{return process_!=nullptr;}
    void launch(const std::filesystem::path &data, std::span<const std::string> extra = {},
                Edition edition = Edition::Alpha3){
        if(active())throw std::runtime_error("A MAX player is already running");
        if(!available(data, edition))throw std::runtime_error("MAX game component or game files are missing");
        std::vector<std::string> text{utf8(executable(edition)),"--data",utf8(std::filesystem::absolute(data))};
        text.insert(text.end(),extra.begin(),extra.end());std::vector<const char *> args;
        for(const auto &s:text)args.push_back(s.c_str());args.push_back(nullptr);
        process_=SDL_CreateProcess(args.data(),false);if(!process_)throw std::runtime_error(SDL_GetError());
    }
    std::optional<int> poll(){
        if(!process_)return {};
        int status;if(!SDL_WaitProcess(process_,false,&status))return {};
        SDL_DestroyProcess(process_);process_=nullptr;return status;
    }
    void stop(){if(process_){SDL_KillProcess(process_,true);int status;SDL_WaitProcess(process_,true,&status);SDL_DestroyProcess(process_);process_=nullptr;}}
};
}
