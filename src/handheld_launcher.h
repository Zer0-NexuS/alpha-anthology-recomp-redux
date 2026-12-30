#pragma once
#include "handheld_video.h"
#include "window_shortcut.h"
#include <SDL3/SDL.h>
#include <sodium.h>
#include <array>
#include <fstream>
#include <optional>
#include <span>
#include <vector>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace alpha {
class HandheldLauncher {
    SDL_Process *process_=nullptr;
    std::string key_;
#ifdef _WIN32
    HWND controlledWindow_=nullptr;
    DWORD processId()const{
        return process_?DWORD(SDL_GetNumberProperty(SDL_GetProcessProperties(process_),SDL_PROP_PROCESS_PID_NUMBER,0)):0;
    }
    HWND gameWindow()const{
        struct Search {DWORD process; HWND window;};
        Search search{processId(),nullptr};
        if(!search.process)return nullptr;
        EnumWindows([](HWND window,LPARAM context)->BOOL{
            auto &state=*reinterpret_cast<Search*>(context);
            DWORD process=0;
            GetWindowThreadProcessId(window,&process);
            if(process!=state.process||!IsWindowVisible(window)||GetWindow(window,GW_OWNER))return TRUE;
            state.window=window;return FALSE;
        },reinterpret_cast<LPARAM>(&search));
        return search.window;
    }
#endif
    static std::filesystem::path executable(const std::filesystem::path &runtime){
#ifdef _WIN32
        return runtime/"retroarch.exe";
#else
        return runtime/"retroarch";
#endif
    }
    static std::filesystem::path core(const std::filesystem::path &runtime,const HandheldProfile &p){
#ifdef _WIN32
        return runtime/"cores"/(std::string(p.core)+"_libretro.dll");
#else
        return runtime/"cores"/(std::string(p.core)+"_libretro.so");
#endif
    }
    static void write(const std::filesystem::path &path,const std::string &text){
        std::ofstream file(path,std::ios::binary|std::ios::trunc);file<<text;file.flush();
        if(!file)throw std::runtime_error("Could not write handheld configuration");
    }
    static void validateContent(const std::filesystem::path &path,const HandheldProfile &p){
        std::ifstream file(path,std::ios::binary|std::ios::ate);
        if(!file||file.tellg()!=std::streamoff(p.bytes))throw std::runtime_error("Original console game file is missing or has changed");
        std::vector<unsigned char> bytes(static_cast<size_t>(file.tellg()));file.seekg(0);file.read(reinterpret_cast<char*>(bytes.data()),bytes.size());
        if(!file)throw std::runtime_error("Could not read handheld game file");
        std::array<unsigned char,crypto_hash_sha256_BYTES> hash{};crypto_hash_sha256(hash.data(),bytes.data(),bytes.size());
        std::array<char,crypto_hash_sha256_BYTES*2+1> text{};sodium_bin2hex(text.data(),text.size(),hash.data(),hash.size());
        if(std::string_view(text.data())!=p.sha)throw std::runtime_error("Original handheld game identity differs");
    }
public:
    HandheldLauncher()=default;HandheldLauncher(const HandheldLauncher &)=delete;HandheldLauncher &operator=(const HandheldLauncher &)=delete;
    ~HandheldLauncher(){stop();}
    bool active()const{return process_!=nullptr;}
    const std::string &key()const{return key_;}
#ifdef _WIN32
    bool drivesForeground(){
        const HWND window=gameWindow();
        if(!window)return false;
        // The runtime recreates its top-level window on a mode switch.
        // Only address the window owned by this launcher’s child process.
        wchar_t label[192]={};
        GetWindowTextW(window,label,192);
        if(std::wstring_view(label)!=shell::titleW){
            DWORD_PTR result=0;
            SendMessageTimeoutW(window,WM_SETTEXT,0,reinterpret_cast<LPARAM>(shell::titleW),
                SMTO_ABORTIFHUNG|SMTO_BLOCK,25,&result);
        }
        if(controlledWindow_!=window){
            if(const HMENU system=GetSystemMenu(window,FALSE)){
                EnableMenuItem(system,SC_CLOSE,MF_BYCOMMAND|MF_GRAYED);
                DrawMenuBar(window);
            }
            controlledWindow_=window;
        }
        return GetForegroundWindow()==window;
    }
    void restoreFocus()const{if(const HWND window=gameWindow())SetForegroundWindow(window);}
    bool requestClose()const{const HWND window=gameWindow();return window&&PostMessageW(window,WM_CLOSE,0,0)!=0;}
#endif
    static bool available(const std::filesystem::path &data,const HandheldProfile &p){
        const auto runtime=data/"retroarch";std::error_code ec;
        for(const auto &path:{executable(runtime),core(runtime,p),runtime/"overlays"/p.bezel,data.parent_path()/p.key/(std::string("game.")+p.extension)})
            if(!std::filesystem::is_regular_file(path,ec))return false;
        if(!std::filesystem::is_regular_file(p.lcd?runtime/"shaders/handheld/lcd3x.glslp":runtime/"filters/video/Normal2x.filt",ec))return false;
        return true;
    }
    void launch(const std::filesystem::path &data,const HandheldProfile &p,const std::filesystem::path &user,int width,int height,bool muted,std::span<const std::string> extra={}){
        if(active())throw std::runtime_error("A handheld game is already running");
        if(!available(data,p))throw std::runtime_error("Portable handheld component or game files are missing");
        const auto runtime=data/"retroarch",content=data.parent_path()/p.key/(std::string("game.")+p.extension),prefs=user/"handheld"/p.key;
        validateContent(content,p);
        for(const char *folder:{"saves","states","screenshots","system"})std::filesystem::create_directories(prefs/folder);
        DisplayPrefs video;
        video.load(user,p.key,p.lcd?VideoFilter::Nearest:VideoFilter::Normal2x);
        const auto layout=gameLayout(p,width,height,video);
        if(video.configured){
            write(prefs/"x4.glsl",portableFilter(video.flags));
            write(prefs/"x4.glslp",portablePreset());
        }
        write(prefs/"overlay.cfg",handheldOverlayConfig(p,layout,runtime));write(prefs/"retroarch.cfg",portableConfig(p,layout,runtime,prefs,muted,video));
        std::vector<std::string> text{handheldPath(executable(runtime)),"--config",handheldPath(prefs/"retroarch.cfg"),
            "--set-shader",video.configured?handheldPath(prefs/"x4.glslp"):p.lcd?handheldPath(runtime/"shaders/handheld/lcd3x.glslp"):std::string{},"--verbose","--log-file",handheldPath(prefs/"retroarch.log"),
            "--libretro",handheldPath(core(runtime,p))};
        text.insert(text.end(),extra.begin(),extra.end());text.push_back(handheldPath(content));std::vector<const char *> args;
        for(const auto &s:text)args.push_back(s.c_str());args.push_back(nullptr);
        process_=SDL_CreateProcess(args.data(),false);if(!process_)throw std::runtime_error(SDL_GetError());key_=p.key;
#ifdef _WIN32
        controlledWindow_=nullptr;
#endif
    }
    std::optional<int> poll(){
        if(!process_)return {};int status;if(!SDL_WaitProcess(process_,false,&status))return {};
        SDL_DestroyProcess(process_);process_=nullptr;return status;
    }
    void stop(){if(process_){SDL_KillProcess(process_,true);int status;SDL_WaitProcess(process_,true,&status);SDL_DestroyProcess(process_);process_=nullptr;}}
};
}
