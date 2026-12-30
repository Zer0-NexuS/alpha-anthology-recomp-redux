#pragma once
#include <SDL3/SDL.h>
namespace alpha::shell {
inline constexpr char title[]="Street Fighter Alpha Anthology v1.3";
inline constexpr wchar_t titleW[]=L"Street Fighter Alpha Anthology v1.3";
// Consume the release too, even if Alt was released first.
class FullscreenShortcut {
    unsigned held=0;
public:
    template<class Toggle> bool handle(const SDL_Event& e,Toggle toggle){
        if(e.type==SDL_EVENT_WINDOW_FOCUS_LOST){held=0;return false;}
        if(e.type!=SDL_EVENT_KEY_DOWN&&e.type!=SDL_EVENT_KEY_UP)return false;
        unsigned key=e.key.scancode==SDL_SCANCODE_RETURN?1u:e.key.scancode==SDL_SCANCODE_KP_ENTER?2u:0u;
        if(!key)return false;
        if(e.type==SDL_EVENT_KEY_UP){const bool caught=held&key;held&=~key;return caught;}
        if(held&key)return true;
        if(!(e.key.mod&SDL_KMOD_ALT))return false;
        if(!e.key.repeat){held|=key;toggle();}
        return true;
    }
};
}
