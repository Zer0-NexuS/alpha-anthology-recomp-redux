#pragma once
#include "control_catalog.h"

namespace alpha {

inline std::vector<rhk::ui::Action> collectionControlActions(){
    auto actions=controlActions();
    using namespace rhk::ui;
    actions.push_back({"extra1","EXTRA BUTTON 1 (L1)",{SDL_SCANCODE_UNKNOWN,SDL_SCANCODE_UNKNOWN},
                      {PadKind::AxisPositive,SDL_GAMEPAD_AXIS_LEFT_TRIGGER}});
    actions.push_back({"extra2","EXTRA BUTTON 2 (L2)",{SDL_SCANCODE_UNKNOWN,SDL_SCANCODE_UNKNOWN},
                      {PadKind::AxisPositive,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER}});
    return actions;
}

inline bool loadCollectionControls(rhk::ui::InputMapper& target,const std::filesystem::path& path,std::string& error,bool persistMigration=true){
    if(target.load(path,error))return true;
    std::error_code statusError;
    if(!std::filesystem::is_regular_file(path,statusError))return false;
    rhk::ui::InputMapper legacy(controlActions());
    std::string legacyError;
    if(!legacy.load(path,legacyError))return false;
    using namespace rhk::ui;
    // Clear first so swaps in the assignment API cannot displace old bindings.
    for(unsigned player=0;player<2;++player){
        for(unsigned action=0;action<target.count();++action){
            if(!target.assign_key(player,action,SDL_SCANCODE_UNKNOWN,error)
                ||!target.assign_pad(player,action,{PadKind::None,0},error))return false;
        }
        for(unsigned action=0;action<legacy.count();++action){
            if(!target.assign_key(player,action,legacy.key(player,action),error)
                ||!target.assign_pad(player,action,legacy.binding(player,action),error))return false;
        }
        const auto defaults=collectionControlActions();
        for(unsigned action=legacy.count();action<target.count();++action){
            const auto binding=defaults[action].pad;
            bool occupied=false;
            for(unsigned old=0;old<legacy.count();++old)occupied|=legacy.binding(player,old)==binding;
            if(!occupied&&!target.assign_pad(player,action,binding,error))return false;
        }
    }
    target.deadzone(legacy.deadzone());
    if(!persistMigration)return true; // A title-isolated import never rewrites the legacy shared profile.
    // Retain a valid twelve-action profile for the previous Windows player.
    if(!legacy.save(path.parent_path()/"controllers-before-extra-buttons.ini",error))return false;
    return target.save(path,error);
}

}
