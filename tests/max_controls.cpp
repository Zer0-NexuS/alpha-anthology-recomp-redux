#include "../src/control_catalog.h"
#include "../src/max_controls.h"
#include <cstdio>
#include <cstdlib>
#include <memory>

static unsigned checks;
#define CHECK(c) do{++checks;if(!(c)){fprintf(stderr,"MAX input check %u line %d: %s\n",checks,__LINE__,#c);exit(1);}}while(0)
struct Pad{
    SDL_JoystickID id;SDL_Joystick *joystick;
    Pad(){SDL_VirtualJoystickDesc d{};SDL_INIT_INTERFACE(&d);d.type=SDL_JOYSTICK_TYPE_GAMEPAD;d.naxes=SDL_GAMEPAD_AXIS_COUNT;d.nbuttons=SDL_GAMEPAD_BUTTON_COUNT;d.button_mask=(1u<<d.nbuttons)-1;d.axis_mask=(1u<<d.naxes)-1;d.name="MAX validation controller";id=SDL_AttachVirtualJoystick(&d);CHECK(id);joystick=SDL_OpenJoystick(id);CHECK(joystick);SDL_SetJoystickVirtualAxis(joystick,4,-32768);SDL_SetJoystickVirtualAxis(joystick,5,-32768);SDL_UpdateJoysticks();}
    void button(SDL_GamepadButton b,bool v){CHECK(SDL_SetJoystickVirtualButton(joystick,b,v));SDL_UpdateJoysticks();}
    void axis(SDL_GamepadAxis a,int16_t v){CHECK(SDL_SetJoystickVirtualAxis(joystick,a,v));SDL_UpdateJoysticks();}
    ~Pad(){SDL_CloseJoystick(joystick);SDL_DetachVirtualJoystick(id);}
};
int main(){
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");CHECK(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD));
    {
        auto pad=std::make_unique<Pad>();rhk::ui::InputMapper mapper(alpha::controlActions());
        constexpr SDL_GamepadButton buttons[]{SDL_GAMEPAD_BUTTON_DPAD_RIGHT,SDL_GAMEPAD_BUTTON_DPAD_LEFT,SDL_GAMEPAD_BUTTON_DPAD_DOWN,SDL_GAMEPAD_BUTTON_DPAD_UP,SDL_GAMEPAD_BUTTON_WEST,SDL_GAMEPAD_BUTTON_NORTH,SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,SDL_GAMEPAD_BUTTON_SOUTH,SDL_GAMEPAD_BUTTON_EAST,SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,SDL_GAMEPAD_BUTTON_START,SDL_GAMEPAD_BUTTON_BACK};
        constexpr uint32_t expected[]{0x20,0x80,0x40,0x10,0x8000,0x1000,0x100,0x4000,0x2000,0x200,8,1};
        for(unsigned i=0;i<12;++i){pad->button(buttons[i],true);CHECK(alpha::MaxButtons(mapper.sample(0))==expected[i]);pad->button(buttons[i],false);CHECK(alpha::MaxButtons(mapper.sample(0))==0);}
        pad->axis(SDL_GAMEPAD_AXIS_LEFTX,32767);CHECK(alpha::MaxButtons(mapper.sample(0))==0x20);CHECK(alpha::MaxAnalog(SDL_GetGamepadAxis(mapper.device(0),SDL_GAMEPAD_AXIS_LEFTX))==255);
        pad->axis(SDL_GAMEPAD_AXIS_LEFTX,-32768);CHECK(alpha::MaxButtons(mapper.sample(0))==0x80);CHECK(alpha::MaxAnalog(SDL_GetGamepadAxis(mapper.device(0),SDL_GAMEPAD_AXIS_LEFTX))==0);
        pad->axis(SDL_GAMEPAD_AXIS_LEFTX,0);pad->axis(SDL_GAMEPAD_AXIS_LEFTY,32767);CHECK(alpha::MaxButtons(mapper.sample(0))==0x40);
        pad->axis(SDL_GAMEPAD_AXIS_LEFTY,-32768);CHECK(alpha::MaxButtons(mapper.sample(0))==0x10);pad->axis(SDL_GAMEPAD_AXIS_LEFTY,0);
        CHECK(alpha::MaxAnalog(0)==128);CHECK(alpha::MaxButtons(0xFFF)==0xF3F9);CHECK(alpha::MaxButtons(1ull<<40)==0);
        for(int i=-32767;i<=32767;++i)CHECK(alpha::MaxAnalog(i)>=alpha::MaxAnalog(i-1));
        pad.reset();SDL_Event event;while(SDL_PollEvent(&event))mapper.event(event);CHECK(mapper.device(0)==nullptr);CHECK(mapper.sample(0)==0);
        pad=std::make_unique<Pad>();while(SDL_PollEvent(&event))mapper.event(event);CHECK(mapper.device(0)!=nullptr);pad->button(SDL_GAMEPAD_BUTTON_START,true);CHECK(alpha::MaxButtons(mapper.sample(0))==8);pad->button(SDL_GAMEPAD_BUTTON_START,false);
    }
    SDL_Quit();printf("MAX controls: %u checks; all twelve buttons, stick directions/range, neutral, monotonic conversion, disconnect/reconnect; SDL virtual device\n",checks);
}
