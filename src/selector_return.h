#pragma once
#include "../third_party/RecompHostKit/include/recomp_hostkit/overlay_sdl.hpp"
#include <cstdint>
#include <string>
namespace alpha {
// Child windows can close with Enter/A/mouse still held. Drain that input and
// require neutral controls before the restored selector can accept a new action.
class SelectorReturnInput {
    bool blocked_=false;
public:
    void arm(){blocked_=true;}
    bool blocked()const{return blocked_;}
    void afterPump(bool neutral){if(neutral)blocked_=false;}
    bool consume(const SDL_Event& e)const{
        if(e.type==SDL_EVENT_KEY_DOWN&&e.key.repeat&&
           (e.key.scancode==SDL_SCANCODE_RETURN||e.key.scancode==SDL_SCANCODE_KP_ENTER))return true;
        if(!blocked_)return false;
        return e.type==SDL_EVENT_KEY_DOWN||e.type==SDL_EVENT_KEY_UP||e.type==SDL_EVENT_TEXT_INPUT||
            e.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN||e.type==SDL_EVENT_GAMEPAD_BUTTON_UP||e.type==SDL_EVENT_GAMEPAD_AXIS_MOTION||
            e.type==SDL_EVENT_MOUSE_BUTTON_DOWN||e.type==SDL_EVENT_MOUSE_BUTTON_UP||e.type==SDL_EVENT_MOUSE_MOTION||e.type==SDL_EVENT_MOUSE_WHEEL||
            e.type==SDL_EVENT_WINDOW_FOCUS_LOST;
    }
};
inline void suspendSelectorForChild(rhk::ui::Menu& menu,rhk::ui::SdlOverlay& overlay){
    menu.close(true);overlay.update(0,menu); // clear the overlay's held direction/repeat
}
inline void restoreSelectorFromChild(SDL_Window* window,rhk::ui::Menu& menu,rhk::ui::SdlOverlay& overlay,
                                     unsigned selected,SelectorReturnInput& input){
    suspendSelectorForChild(menu,overlay);menu.open(true,"root");menu.select(selected);input.arm();
    SDL_ShowWindow(window);SDL_RaiseWindow(window);
}
inline std::string maxExitNotice(int status){
    if(!status)return {};
    // Windows STATUS_CONTROL_C_EXIT identifies an explicit console interrupt.
    // Native failures (including70) remain errors and are never suppressed.
    if(std::uint32_t(status)==0xc000013au)return "MAX CLOSED";
    return "MAX CLOSED WITH ERROR "+std::to_string(status);
}
}
