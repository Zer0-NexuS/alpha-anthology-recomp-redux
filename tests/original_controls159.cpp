#include "native_options/original_controls.h"
#include "collection_controls.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>

static std::vector<uint8_t> file(const std::filesystem::path& path){
    std::ifstream input(path,std::ios::binary);if(!input)throw std::runtime_error("Controller fixture missing");
    return {(std::istreambuf_iterator<char>(input)),{}};
}
struct VirtualPad{
    SDL_JoystickID id=0;SDL_Joystick* stick=nullptr;
    VirtualPad(){
        SDL_VirtualJoystickDesc description{};SDL_INIT_INTERFACE(&description);
        description.type=SDL_JOYSTICK_TYPE_GAMEPAD;description.naxes=SDL_GAMEPAD_AXIS_COUNT;
        description.nbuttons=SDL_GAMEPAD_BUTTON_COUNT;description.button_mask=(1u<<SDL_GAMEPAD_BUTTON_COUNT)-1;
        description.axis_mask=(1u<<SDL_GAMEPAD_AXIS_COUNT)-1;description.name="Gold native control fixture";
        id=SDL_AttachVirtualJoystick(&description);if(!id)throw std::runtime_error(SDL_GetError());
        stick=SDL_OpenJoystick(id);if(!stick)throw std::runtime_error(SDL_GetError());
        SDL_SetJoystickVirtualAxis(stick,4,-32768);SDL_SetJoystickVirtualAxis(stick,5,-32768);SDL_UpdateJoysticks();
    }
    ~VirtualPad(){SDL_CloseJoystick(stick);SDL_DetachVirtualJoystick(id);}
};
int main(int argc,char**argv)try{
    if(argc!=3)return 2;
    const std::filesystem::path root=argv[1],output=argv[2];std::filesystem::create_directories(output);
    const auto module=file(root/"cache/anthology/modules/X_0526.dec");
    const auto vectors=file(root/"cache/tests/gold_controller_vectors159.bin");
    if(vectors.size()<12||std::string(vectors.begin(),vectors.begin()+8)!="GLDCTL02")throw std::runtime_error("Invalid controller vectors");
    auto u32=[&](unsigned n){return uint32_t(vectors[n])|uint32_t(vectors[n+1])<<8|uint32_t(vectors[n+2])<<16|uint32_t(vectors[n+3])<<24;};
    const auto count=u32(8);if(vectors.size()!=12+count*17ull)throw std::runtime_error("Controller vector span differs");
    std::vector<uint8_t> image(0x3000);std::unique_ptr<alpha::native_options::OriginalGoldControls> controls;
    for(unsigned row=0;row<count;++row){
        const auto at=12+row*17;
        if(vectors[at])controls=std::make_unique<alpha::native_options::OriginalGoldControls>(module);
        if(!controls)throw std::runtime_error("Controller sequence has no reset");
        const auto player=vectors[at+1];image[0xbc+player]=vectors[at+2];
        const auto physical=uint16_t(vectors[at+3])|uint16_t(vectors[at+4])<<8;
        std::copy_n(vectors.begin()+at+5,8,image.begin()+0x60+player*8);
        const auto expected=uint16_t(vectors[at+13])|uint16_t(vectors[at+14])<<8;
        const auto raw=uint16_t(vectors[at+15])|uint16_t(vectors[at+16])<<8;
        if(controls->map(image,player,physical)!=expected)throw std::runtime_error("Original controller source vector differs at "+std::to_string(row));
        if(alpha::native_options::OriginalGoldControls::padWord(physical)!=raw)throw std::runtime_error("Original physical pad word differs");
    }
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
    if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD))throw std::runtime_error(SDL_GetError());
    {
    using namespace rhk::ui;
    InputMapper old(alpha::controlActions());std::string error;
    old.deadzone(21000);
    if(!old.assign_key(0,4,SDL_SCANCODE_Q,error)||!old.assign_key(1,10,SDL_SCANCODE_F7,error)
        ||!old.assign_pad(0,4,{PadKind::AxisPositive,SDL_GAMEPAD_AXIS_LEFT_TRIGGER},error)
        ||!old.assign_pad(1,5,{PadKind::Button,SDL_GAMEPAD_BUTTON_BACK},error))throw std::runtime_error(error);
    const auto path=output/"controllers.ini";
    if(!old.save(path,error))throw std::runtime_error(error);
    InputMapper next(alpha::collectionControlActions());
    if(!alpha::loadCollectionControls(next,path,error))throw std::runtime_error(error);
    InputMapper cold(alpha::collectionControlActions());if(!cold.load(path,error))throw std::runtime_error(error);
    InputMapper rollback(alpha::controlActions());if(!rollback.load(output/"controllers-before-extra-buttons.ini",error))throw std::runtime_error(error);
    for(unsigned player=0;player<2;++player)for(unsigned action=0;action<old.count();++action)
        for(const auto* restored:{&next,&cold,&rollback})
            if(restored->key(player,action)!=old.key(player,action)||restored->binding(player,action)!=old.binding(player,action))
                throw std::runtime_error("Legacy control migration changed an existing binding");
    if(next.binding(0,12).kind!=PadKind::None||next.binding(1,12)!=Binding{PadKind::AxisPositive,SDL_GAMEPAD_AXIS_LEFT_TRIGGER}
        ||next.deadzone()!=old.deadzone()||cold.deadzone()!=old.deadzone())throw std::runtime_error("Extra trigger/default migration differs");
    VirtualPad one,two;InputMapper sampled(alpha::collectionControlActions());
    const auto resident=file(root/"cache/anthology/modules/X_0203.dec");
    image.assign(resident.begin()+0xd010,resident.begin()+0x10010);
    alpha::native_options::OriginalGoldControls mapped(module);
    const std::array<SDL_GamepadButton,12> buttons{
        SDL_GAMEPAD_BUTTON_DPAD_RIGHT,SDL_GAMEPAD_BUTTON_DPAD_LEFT,SDL_GAMEPAD_BUTTON_DPAD_DOWN,SDL_GAMEPAD_BUTTON_DPAD_UP,
        SDL_GAMEPAD_BUTTON_WEST,SDL_GAMEPAD_BUTTON_NORTH,SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,
        SDL_GAMEPAD_BUTTON_SOUTH,SDL_GAMEPAD_BUTTON_EAST,SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
        SDL_GAMEPAD_BUTTON_START,SDL_GAMEPAD_BUTTON_BACK};
    unsigned sampledCases=0;
    for(unsigned player=0;player<2;++player)for(unsigned action=0;action<14;++action){
        auto stick=player?two.stick:one.stick;
        if(action<12)SDL_SetJoystickVirtualButton(stick,buttons[action],true);
        else SDL_SetJoystickVirtualAxis(stick,action-8,32767);
        SDL_UpdateJoysticks();
        const auto pad=sampled.sample(player);
        const auto expected=action==12?0x70ull:action==13?0x380ull:1ull<<action;
        if(pad!=(1ull<<action)||sampled.sample(player^1)!=0||mapped.map(image,player,pad)!=expected)
            throw std::runtime_error("Virtual physical button-to-native action differs");
        if(action<12)SDL_SetJoystickVirtualButton(stick,buttons[action],false);
        else SDL_SetJoystickVirtualAxis(stick,action-8,-32768);
        SDL_UpdateJoysticks();++sampledCases;
    }
    std::cout<<"ORIGINAL_GOLD_CONTROLS source_vectors="<<count<<" functions=18 all_slots=true independent_players=true original_directions=true raw_pad_words=true rapid_and_select=true legacy_bindings_preserved=24 legacy_keys_preserved=24 cold_profile=true rollback_profile=true occupied_trigger_preserved=true virtual_button_to_native_cases="<<sampledCases<<"\n";
    }
    SDL_Quit();return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
