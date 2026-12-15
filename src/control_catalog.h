#pragma once
#include "../third_party/RecompHostKit/include/recomp_hostkit/input.hpp"
namespace alpha {
using namespace rhk::ui;
inline std::vector<rhk::ui::Action> controlActions() {
    using K=SDL_Scancode;
    const char *ids[]={"right","left","down","up","lp","mp","hp","lk","mk","hk","start","coin"};
    const char *names[]={"RIGHT","LEFT","DOWN","UP","LIGHT PUNCH","MEDIUM PUNCH","HEAVY PUNCH","LIGHT KICK","MEDIUM KICK","HEAVY KICK","START","SELECT / COIN"};
    K p1[]={SDL_SCANCODE_RIGHT,SDL_SCANCODE_LEFT,SDL_SCANCODE_DOWN,SDL_SCANCODE_UP,SDL_SCANCODE_Z,SDL_SCANCODE_X,SDL_SCANCODE_C,SDL_SCANCODE_V,SDL_SCANCODE_B,SDL_SCANCODE_N,SDL_SCANCODE_RETURN,SDL_SCANCODE_RSHIFT};
    K p2[]={SDL_SCANCODE_D,SDL_SCANCODE_A,SDL_SCANCODE_S,SDL_SCANCODE_W,SDL_SCANCODE_U,SDL_SCANCODE_I,SDL_SCANCODE_O,SDL_SCANCODE_J,SDL_SCANCODE_K,SDL_SCANCODE_L,SDL_SCANCODE_TAB,SDL_SCANCODE_LSHIFT};
    Binding pads[]={{PadKind::Direction,3},{PadKind::Direction,2},{PadKind::Direction,1},{PadKind::Direction,0},
        {PadKind::Button,SDL_GAMEPAD_BUTTON_WEST},{PadKind::Button,SDL_GAMEPAD_BUTTON_NORTH},{PadKind::Button,SDL_GAMEPAD_BUTTON_LEFT_SHOULDER},
        {PadKind::Button,SDL_GAMEPAD_BUTTON_SOUTH},{PadKind::Button,SDL_GAMEPAD_BUTTON_EAST},{PadKind::Button,SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER},
        {PadKind::Button,SDL_GAMEPAD_BUTTON_START},{PadKind::Button,SDL_GAMEPAD_BUTTON_BACK}};
    std::vector<Action> out;
    for(unsigned i=0;i<12;++i) out.push_back({ids[i],names[i],{p1[i],p2[i]},pads[i]});
    return out;
}
}
