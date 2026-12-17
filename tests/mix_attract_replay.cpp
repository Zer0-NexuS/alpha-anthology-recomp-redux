#include "../src/scene_composition.h"
#include "../third_party/cps2recomp/runtime/native.h"
#include <sodium.h>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <set>

static cps2recomp::NativeFn attractCharacterOriginal=nullptr;
static uint64_t attractCharacterCalls=0;
static cps2recomp::NativeFn attractSwitchOriginal=nullptr;
static uint64_t attractSwitchCalls=0;
static void observeAttractCharacter(cps2recomp::M68K &cpu){
    ++attractCharacterCalls;attractCharacterOriginal(cpu);
}
static void observeAttractSwitch(cps2recomp::M68K &cpu){
    ++attractSwitchCalls;attractSwitchOriginal(cpu);
}

int main(int argc, char** argv) try {
    if (argc != 4 || sodium_init()<0) return 2;
    auto media = std::make_shared<alpha::Assets>(argv[1]);
    if (!media->mix) return 2;
    std::filesystem::path folder = argv[2];
    std::filesystem::create_directories(folder);
    alpha::NativeGame game(media);
    game.wideGameplay(false);
    auto& board = game.machine();
    const auto *productionCode=board.cpu.nativeCode;
    auto observedCode=*productionCode;
    std::vector<cps2recomp::NativeEntry> observedEntries(productionCode->entries,productionCode->entries+productionCode->entryCount);
    const auto observed=std::lower_bound(observedEntries.begin(),observedEntries.end(),0x45532u,[](const auto &entry,uint32_t pc){return entry.address<pc;});
    if(observed!=observedEntries.end()&&observed->address==0x45532){
        attractCharacterOriginal=observed->fn;observed->fn=observeAttractCharacter;
        observedCode.entries=observedEntries.data();board.cpu.nativeCode=&observedCode;
    }
    const auto switchEntry=std::lower_bound(observedEntries.begin(),observedEntries.end(),0x59318u,[](const auto &entry,uint32_t pc){return entry.address<pc;});
    if(switchEntry!=observedEntries.end()&&switchEntry->address==0x59318){
        attractSwitchOriginal=switchEntry->fn;switchEntry->fn=observeAttractSwitch;
        observedCode.entries=observedEntries.data();board.cpu.nativeCode=&observedCode;
    }
    unsigned phase = ~0u, step = ~0u;
    bool title = false, attractMatch = false;
    const unsigned fields=std::string_view(argv[3])=="--long"?120000u:12000u;
    const std::set<unsigned> capture{180, 1315, 1500, 2300, 3200, 4500, 6200, 8900, 10400, 11999};
    for (unsigned field = 0; field < fields; ++field) {
        const bool picture = capture.contains(field)||(field>=12000&&field%6000==0)||field==fields-1;
        board.drawing = picture;
        game.step({});
        const auto current = board.Read16(0xff8000), currentStep = board.Read16(0xff8004);
        if (phase != current || step != currentStep) {
            std::cout << "field=" << field << " phase=" << std::hex << current << '/' << currentStep << " pc=" << board.cpu.pc << std::dec << std::endl;
            if (current == 0x10 && currentStep == 2) title = true;
            if (current >= 0x18 && current <= 0x2a) attractMatch = true;
            phase = current;
            step = currentStep;
        }
        if (!picture) continue;
        const alpha::SceneFrame frame{cps2recomp::Video::kTurboWidth, cps2recomp::Video::kTurboHeight, alpha::ReadMixFrame(game)};
        std::ofstream image(folder/(std::to_string(field)+".ppm"),std::ios::binary);
        image << "P6\n" << frame.width << ' ' << frame.height << "\n255\n";
        for (auto colour : frame.pixels) {
            const char rgb[]{char(colour),char(colour>>8),char(colour>>16)};
            image.write(rgb,3);
        }
    }
    board.cpu.nativeCode=productionCode;
    if(fields>12000&&!attractCharacterCalls)throw std::runtime_error("Extended MIX attract did not exercise character handler 045532");
    if(fields>12000&&!attractSwitchCalls)throw std::runtime_error("Extended MIX attract did not exercise signed-switch handler 059318");
    std::cout << "MIX_ATTRACT_CHARACTER 045532 calls="<<attractCharacterCalls<<'\n';
    std::cout << "MIX_ATTRACT_SIGNED_SWITCH 059318 calls="<<attractSwitchCalls<<'\n';
    std::cout << "PASS idle fields="<<fields<<" interpreted=" << board.cpu.interpreted << '/' << board.soundCpu.interpreted
              << " title observed=" << title << " attract later phase=" << attractMatch << std::endl;
    return !title || !attractMatch || board.cpu.interpreted || board.soundCpu.interpreted;
} catch (const std::exception& e) {std::cerr << e.what() << '\n';return 1;}
