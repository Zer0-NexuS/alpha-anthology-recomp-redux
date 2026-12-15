#include "../src/control_catalog.h"
#include <cstdio>
#include <stdexcept>
#include <fstream>
using namespace rhk::ui;
void requireAt(bool ok,int line){if(!ok)throw std::runtime_error("Controller contract check failed at line "+std::to_string(line));}
#define require(condition) requireAt((condition),__LINE__)
struct Pad {
    SDL_JoystickID id;SDL_Joystick *stick;
    Pad(){SDL_VirtualJoystickDesc d{};SDL_INIT_INTERFACE(&d);d.type=SDL_JOYSTICK_TYPE_GAMEPAD;d.naxes=SDL_GAMEPAD_AXIS_COUNT;d.nbuttons=SDL_GAMEPAD_BUTTON_COUNT;d.button_mask=(1u<<SDL_GAMEPAD_BUTTON_COUNT)-1;d.axis_mask=(1u<<SDL_GAMEPAD_AXIS_COUNT)-1;d.name="Alpha test controller";id=SDL_AttachVirtualJoystick(&d);require(id);stick=SDL_OpenJoystick(id);require(stick);SDL_SetJoystickVirtualAxis(stick,4,-32768);SDL_SetJoystickVirtualAxis(stick,5,-32768);SDL_UpdateJoysticks();}
    void button(SDL_GamepadButton b,bool on){require(SDL_SetJoystickVirtualButton(stick,b,on));SDL_UpdateJoysticks();}
    ~Pad(){SDL_CloseJoystick(stick);SDL_DetachVirtualJoystick(id);}
};
int main()try{
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");require(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD));
    unsigned checks=0;
    {Pad one,two;InputMapper mapper(alpha::controlActions());
    SDL_GamepadButton buttons[]={SDL_GAMEPAD_BUTTON_DPAD_RIGHT,SDL_GAMEPAD_BUTTON_DPAD_LEFT,SDL_GAMEPAD_BUTTON_DPAD_DOWN,SDL_GAMEPAD_BUTTON_DPAD_UP,
        SDL_GAMEPAD_BUTTON_WEST,SDL_GAMEPAD_BUTTON_NORTH,SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,SDL_GAMEPAD_BUTTON_SOUTH,SDL_GAMEPAD_BUTTON_EAST,SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,SDL_GAMEPAD_BUTTON_START,SDL_GAMEPAD_BUTTON_BACK};
    for(unsigned player=0;player<2;++player)for(unsigned i=0;i<12;++i){auto &pad=player?two:one;pad.button(buttons[i],true);require(mapper.sample(player)==(1u<<i));require(mapper.sample(player^1)==0);pad.button(buttons[i],false);++checks;}
    // SDL's global keyboard state needs an OS event source; pushed events do not
    // change it. Verify keyboard capture/persistence without claiming hardware input.
    mapper.capture(Capture::Keyboard,0,4);SDL_Event key{};key.type=SDL_EVENT_KEY_UP;key.key.scancode=SDL_SCANCODE_Z;mapper.event(key);key.type=SDL_EVENT_KEY_DOWN;key.key.scancode=SDL_SCANCODE_P;require(mapper.event(key)==InputEvent::Changed);require(mapper.key(0,4)==SDL_SCANCODE_P);key.type=SDL_EVENT_KEY_UP;mapper.event(key);
    std::string error;require(mapper.assign_pad(0,4,{PadKind::Button,SDL_GAMEPAD_BUTTON_SOUTH},error));one.button(SDL_GAMEPAD_BUTTON_SOUTH,true);require(mapper.sample(0)==0x10);one.button(SDL_GAMEPAD_BUTTON_SOUTH,false);
    auto path=std::filesystem::temp_directory_path()/"alpha_controller_check"/"controllers.ini";
    require(mapper.save(path,error));mapper.reset();require(mapper.load(path,error));require(mapper.key(0,4)==SDL_SCANCODE_P);one.button(SDL_GAMEPAD_BUTTON_SOUTH,true);require(mapper.sample(0)==0x10);one.button(SDL_GAMEPAD_BUTTON_SOUTH,false);
    {std::ofstream bad(path);bad<<"CORRUPT";}require(!mapper.load(path,error));one.button(SDL_GAMEPAD_BUTTON_SOUTH,true);require(mapper.sample(0)==0x10);one.button(SDL_GAMEPAD_BUTTON_SOUTH,false);
    {Pad third;SDL_Event e;while(SDL_PollEvent(&e))mapper.event(e);mapper.select_device(1,third.id);third.button(SDL_GAMEPAD_BUTTON_START,true);require(mapper.sample(1)==0x400&&mapper.sample(0)==0);third.button(SDL_GAMEPAD_BUTTON_START,false);}
    SDL_Event e;while(SDL_PollEvent(&e))mapper.event(e);require(mapper.sample(0)==0&&mapper.sample(1)==0);
    std::filesystem::remove_all(path.parent_path());
    }
    SDL_Quit();std::printf("Alpha controls: %u/24 virtual-gamepad button cases passed; keyboard capture, player isolation, remap persistence, corrupt-file rejection and hotplug passed. Physical keyboard/controllers remain untested.\n",checks);return 0;
}catch(const std::exception &e){std::fprintf(stderr,"%s\n",e.what());return 2;}
