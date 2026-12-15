#pragma once
#include <SDL3/SDL.h>
#include <array>
#include <map>
#include "../third_party/cps2recomp/machine/machine.h"

namespace alpha {
struct FeedbackState {
    bool fighting=false;
    std::array<unsigned,2> health{};
    std::array<bool,2> human{true,true};
};
FeedbackState ReadFeedbackState(cps2recomp::Machine &,bool gold=false,bool alpha1=false,bool gemfighter=false);
// Host-side output only. The game snapshot and simulation never read haptics.
class ControllerFeedback {
    struct Pulse {SDL_JoystickID id=0;Uint16 low=0,high=0;Uint64 until=0;bool operator==(const Pulse &)const=default;};
    std::array<Pulse,2> pulses{};
    std::array<SDL_JoystickID,2> devices{};
    std::array<unsigned,2> previousHealth{};
    std::array<bool,2> primed{};
    std::map<SDL_JoystickID,Pulse> sent;
    void synchronize(Uint64 now);
public:
    void observe(const FeedbackState &,std::array<SDL_Gamepad*,2>,std::array<bool,2> enabled,Uint64 now);
    void stop();
    ~ControllerFeedback(){stop();}
};
}
