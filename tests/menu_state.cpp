#include "scene_composition.h"
#include <sodium.h>
#include <fstream>
#include <iostream>
#include <map>
#include <cstdlib>
#include <tuple>

int main(int argc, char** argv) try {
    if (argc < 2 || sodium_init() < 0) return 2;
    auto assets = std::make_shared<alpha::Assets>(argv[1]);
    if(!assets->hyperMax) throw std::runtime_error("Expected the HYPER MAX game identity");
    alpha::NativeGame game(assets);
    std::cout << "Loaded HYPER MAX program and tables through NativeGame\n" << std::flush;
    const auto ticks = argc > 2 ? std::stoul(argv[2]) : 0;
    const bool replay = argc == 5;
    if (replay) game.wideGameplay(true);
    if (const char *control = std::getenv("MAX_REPLAY_CONTROLS")) {
        auto options = game.hyperOptions();
        options.versus = {uint8_t(control[0] == '1'), uint8_t(control[1] == '1')};
        game.hyperOptions(options);
    }
    std::tuple<unsigned, unsigned, unsigned, unsigned, unsigned> previous{};
    std::map<unsigned, rhk::net::Pads> inputs;
    if (replay) {
        std::ifstream movie(argv[3]);
        if (!movie) throw std::runtime_error("Replay file is missing");
        unsigned field, p1, p2;
        while (movie >> std::dec >> field >> std::hex >> p1 >> p2) inputs[field] = {p1, p2};
    }
    alpha::WideScene scene;
    rhk::net::Pads pads{};
    unsigned battle = 0, versusResult = 0;
    unsigned liveBattle = 0;
    auto capture = [&scene, &argv](const char *suffix) {
        const auto path = std::string(argv[4]) + suffix;
        std::ofstream screenshot(path, std::ios::binary);
        screenshot << "P6\n512 224\n255\n";
        for (auto pixel : scene.picture().pixels) {
            const char channels[] = {char(pixel), char(pixel >> 8), char(pixel >> 16)};
            screenshot.write(channels, sizeof(channels));
        }
        if (!screenshot) throw std::runtime_error("Could not save the match capture");
    };
    for (unsigned field = 0; field < ticks; ++field) {
        if (auto at = inputs.find(field); at != inputs.end()) pads = at->second;
        if (!replay) {
            game.step(pads);
            continue;
        }
        scene.step(game, pads);
        auto& machine = game.machine();
        if (field==60 || field==105 || field==125 || field==150 || field==200 || field==235 || field==280) { auto suffix = ".f" + std::to_string(field) + ".ppm"; capture(suffix.c_str()); }
        if (field >= 75 && field < 280) std::cout << "Cur " << field << " " << unsigned(machine.Read8(0xFF4201)) << " " << unsigned(machine.Read8(0xFF80A4)) << " " << unsigned(machine.Read8(0xFF80A9)) << "\n";
        const auto mode = machine.Read16(0xFF8000);
        const auto step = machine.Read16(0xFF8004);
        const auto phase = machine.Read16(0xFF8008);
        const auto status = std::tuple<unsigned, unsigned, unsigned, unsigned, unsigned>(
            mode, step, phase, machine.Read16(0xFF8002), machine.Read16(0xFF8006));
        if (status != previous) {
            auto [m,s,p,sub,round] = status;
            std::cout << "Field " << field << " status " << m << ' ' << s << ' ' << p << ' ' << sub << ' ' << round
                      << " COM " << unsigned(machine.Read8(0xFF4311)) << ' ' << unsigned(machine.Read8(0xFF4310))
                      << " Fighter " << unsigned(machine.Read8(0xFF8517)) << ' ' << unsigned(machine.Read8(0xFF8917)) << '\n';
            previous = status;
        }
        if (mode == 2 && step == 2 && phase == 4 && field == 330) capture(".roster.ppm");
        if (mode == 2 && step == 4 && phase >= 4) ++battle;
        if (mode == 2 && step == 4 && phase >= 6) {
            ++liveBattle;
            if (liveBattle == 90) capture("");
            if (liveBattle == 180) capture(".play180.ppm");
            if (liveBattle == 360) capture(".play360.ppm");
            if (liveBattle == 720) capture(".play720.ppm");
        }
        if (mode == 2 && step == 14 && phase >= 4 && versusResult == 0) {
            versusResult = field + 1;
            capture(".results.ppm");
        }
    }
    std::cout << "Interpreted " << game.machine().cpu.interpreted << std::endl;
    if (game.machine().cpu.interpreted) throw std::runtime_error("Unexpected interpreted code");
    if (replay && !std::getenv("MAX_REPLAY_START_ONLY") && (battle < 135 || (!std::getenv("MAX_REPLAY_BATTLE_ONLY") && !versusResult))) throw std::runtime_error("Replay did not complete a Versus match");
    std::cout << "Native fields executed " << game.machine().frame
              << ", battle fields " << battle << ", results field " << versusResult << "\n";
    return 0;
} catch(const std::exception& problem) {
    std::cerr << problem.what() << "\n";
    return 1;
}
