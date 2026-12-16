#include "../src/scene_composition.h"
#include <sodium.h>
#include <fstream>
#include <iostream>
#include <set>

int main(int argc, char** argv) try {
    if (argc != 4 || sodium_init()<0) return 2;
    auto media = std::make_shared<alpha::Assets>(argv[1]);
    if (!media->mix) return 2;
    std::filesystem::path folder = argv[2];
    std::filesystem::create_directories(folder);
    alpha::NativeGame game(media);
    game.wideGameplay(false);
    auto& board = game.machine();
    unsigned phase = ~0u, step = ~0u;
    bool title = false, attractMatch = false;
    const std::set<unsigned> capture{180, 1315, 1500, 2300, 3200, 4500, 6200, 8900, 10400, 11999};
    for (unsigned field = 0; field < 12000; ++field) {
        const bool picture = capture.contains(field);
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
    std::cout << "PASS idle fields=12000 interpreted=" << board.cpu.interpreted << '/' << board.soundCpu.interpreted
              << " title observed=" << title << " attract later phase=" << attractMatch << std::endl;
    return !title || !attractMatch || board.cpu.interpreted || board.soundCpu.interpreted;
} catch (const std::exception& e) {std::cerr << e.what() << '\n';return 1;}
