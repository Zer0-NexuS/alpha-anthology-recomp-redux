#include "../src/controller_feedback.h"
#include "../src/native_game.h"
#include "../src/gold_program.h"
#include "../src/presentation_options.h"
#include <fstream>
#include <iostream>

void need(bool b,const char *why){if(!b)throw std::runtime_error(std::string(why)+": "+SDL_GetError());}
struct Pad {
    SDL_JoystickID id=0;SDL_Gamepad *pad=nullptr;Uint16 low=0,high=0;unsigned calls=0;
    static bool SDLCALL rumble(void *data,Uint16 low,Uint16 high){auto &p=*static_cast<Pad*>(data);p.low=low;p.high=high;++p.calls;return true;}
    explicit Pad(bool supported=true){SDL_VirtualJoystickDesc d{};SDL_INIT_INTERFACE(&d);d.type=SDL_JOYSTICK_TYPE_GAMEPAD;d.naxes=SDL_GAMEPAD_AXIS_COUNT;d.nbuttons=SDL_GAMEPAD_BUTTON_COUNT;d.button_mask=(1u<<SDL_GAMEPAD_BUTTON_COUNT)-1;d.axis_mask=(1u<<SDL_GAMEPAD_AXIS_COUNT)-1;d.name="Alpha feedback test";d.userdata=this;d.Rumble=supported?rumble:nullptr;id=SDL_AttachVirtualJoystick(&d);need(id,"Virtual pad attachment failed");pad=SDL_OpenGamepad(id);need(pad,"Virtual gamepad open failed");}
    void detach(){if(id){need(SDL_DetachVirtualJoystick(id),"Virtual pad detach failed");id=0;}}
    ~Pad(){SDL_CloseGamepad(pad);if(id)SDL_DetachVirtualJoystick(id);}
};
int main(int argc,char **argv)try{
    if(argc!=3)return 2;
    auto assets=std::make_shared<alpha::Assets>(argv[1]);alpha::NativeGame game(assets);
    std::ifstream file(argv[2],std::ios::binary);std::vector<uint8_t> fixture((std::istreambuf_iterator<char>(file)),{});game.load(fixture);
    const uint8_t source[]={0x1B,0x6D,0xC1,0x11,0x05,0x24,0x1B,0x6D,0xC1,0x10,0x09,0x24};
    if(assets->gold){
        const uint8_t gold[]={0x42,0x2D,0x04,0xA4,0x42,0x2D,0x08,0xA4};
        need(std::equal(gold,gold+8,assets->rom.program.begin()+alpha::goldHumanInitialize),"Gold human/COM initialization operands changed");
    }else need(std::equal(source,source+12,assets->rom.program.begin()+0x4D7DE),"Original human/COM copy operands changed");
    auto original=game.save();auto real=alpha::ReadFeedbackState(game.machine(),assets->gold);need(real.fighting&&real.human[0]&&!real.human[1],"Original combat feedback fields mismatch");need(game.save()==original,"Feedback observation changed native game");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");need(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD),"SDL initialization failed");unsigned checks=0;
    {Pad one,two;alpha::ControllerFeedback feedback;std::array<SDL_Gamepad*,2> pads{one.pad,two.pad};alpha::FeedbackState state{true,{100,100},{true,true}};Uint64 now=SDL_GetTicksNS();
     auto step=[&](std::array<bool,2> enabled=std::array<bool,2>{true,true}){now+=1000000;feedback.observe(state,pads,enabled,now);SDL_UpdateJoysticks();};
     step();need(!one.low&&!two.low,"Initial observation produced a false hit");++checks;
     state.health[0]=90;step();need(one.low&&one.high&&!two.low,"P1 hit reached wrong motor");++checks;
     state.health[1]=80;step();need(one.low&&two.low,"P2 hit did not reach its motor");++checks;
     step({false,true});need(!one.low&&two.low,"Disabling P1 stopped P2 feedback");++checks;
     feedback.stop();state.health={100,100};step();state.health={110,110};step();need(!one.low&&!two.low,"Healing caused vibration");++checks;
     feedback.stop();state.human={false,true};step();state.health[0]=50;step();need(!one.low,"CPU fighter caused controller vibration");++checks;
     state.health[1]=90;step();need(two.low,"P2 feedback setup failed");state.fighting=false;step();need(!one.low&&!two.low,"Noncombat transition did not stop motors");++checks;
     state.fighting=true;state.human={true,true};state.health={20,20};feedback.stop();step();need(!one.low&&!two.low,"Resume created a false damage pulse");++checks;
     state.health[0]=10;step();need(one.low,"Expiry setup failed");now+=200000000;step();need(!one.low&&!two.low,"Feedback did not expire");++checks;
     state.health={100,100};step();state.health[0]=80;step();need(one.low,"Switch setup failed");std::swap(pads[0],pads[1]);state.health[0]=60;step();need(!one.low&&!two.low,"Device reassignment caused a false pulse");++checks;
     feedback.stop();pads={one.pad,one.pad};state.health={100,100};step();state.health={80,90};step();auto combined=one.low;need(combined,"Shared-pad setup failed");step({false,true});need(one.low&&one.low<combined,"Shared-device merge or per-player disabling failed");++checks;
     feedback.stop();one.detach();pads={one.pad,two.pad};state.health={100,100};step();state.health[0]=80;step();need(!SDL_GamepadConnected(one.pad),"Disconnected gamepad remained connected");++checks;
     {Pad unsupported(false);pads={unsupported.pad,nullptr};state.health={100,100};feedback.stop();step();state.health[0]=80;step();feedback.stop();}++checks;
     feedback.stop();
    }
    SDL_Quit();
    for(auto text:{"ALPHA1 1 0","ALPHA2 0 1 1 35 0"}){auto p=alpha::PresentationOptions::decode(text);need(p.vibration==std::array<bool,2>{true,true},"Legacy vibration defaults failed");}
    alpha::PresentationOptions p;p.vibration={false,true};need(alpha::PresentationOptions::decode(p.encode())==p,"Vibration settings persistence failed");
    unsigned badCount=0;for(auto text:{std::string("ALPHA3 0 0 0 100 0 2 0"),std::string("ALPHA3 0 0 0 100 0 1"),std::string("ALPHA3 0 0 0 100 0 -1 1"),p.encode()+"junk",std::string(4097,'x')}){bool rejected=false;try{alpha::PresentationOptions::decode(text);}catch(const std::exception&){rejected=true;}need(rejected,"Invalid feedback setting accepted");++badCount;}
    std::cout<<"Controller feedback: "<<checks<<"/13 SDL virtual-motor scenarios passed; original human/COM operands verified; native snapshot unchanged; legacy/settings round trip and "<<badCount<<" invalid settings passed. Physical motors remain untested.\n";return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<"\n";return 3;}
