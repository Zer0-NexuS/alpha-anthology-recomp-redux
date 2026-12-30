#include "../src/publicity/game_data.h"
#include "../src/publicity/widescreen.h"
#include "publicity_graphics_record.h"

#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;
int main(int argc, char** argv) try {
    if (argc != 7) return 2;
    const fs::path output = argv[2];
    const bool wide = std::string_view(argv[3]) == "16x9";
    const bool japan = std::string_view(argv[4]) == "japan";
    const auto stage = std::stoul(argv[5]);
    const auto health = std::stoul(argv[6], nullptr, 16);
    fs::create_directories(output);
    auto rom = alpha::publicity::load(argv[1], japan);
    cps2recomp::Machine board(rom);
    board.cpuMode = cps2recomp::M68K::Mode::Native;
    board.soundMode = cps2recomp::Z80::Mode::Native;
    board.ownPicture = false;
    board.Reset();
    alpha::publicity::Widescreen widescreen;
    constexpr unsigned start = 3300;
    int meterSpent = -1, knockout = -1;
    unsigned finishFrames = 0;
    for (unsigned field = 0; field <= start + 300; ++field) {
        unsigned pad = 0;
        if (field >= 2100 && field < 2110) pad = 1 << 10;
        if ((field >= 2300 && field < 2310) || (field >= 2500 && field < 2510)) pad = 1 << 4;
        board.players[0] = board.players[1] = pad;
        if (field >= 2800 && field < start && field % 60 < 10) board.players[0] = (1 << 4) | (1 << 7);
        if (field >= 2500 && field <= 2950) board.Write16(0xffae00, uint16_t(stage * 2));
        if (field == start) {
            if (board.Read16(0xff8000) != 2 || board.Read16(0xff8004) != 4 || board.Read16(0xff8008) != 4)
                throw std::runtime_error("Replay did not reach the battle");
            const auto x = board.Read16(0xff8410);
            board.Write16(0xff8810, x + 52);
            board.Write16(0xff84be, 144);
            if (health) board.Write8(health, 1);
            board.nativeVideo.recording = true;
        }
        if (field >= start && field < start+18) {
            constexpr std::array<uint16_t,6> qcf{4,5,1,4,5,1};
            const unsigned step = (field - start) / 3;
            board.players[0] = qcf[step] | (step == 5 ? 0x40 : 0);
        }
        widescreen.beforeFrame(board, wide);
        board.RunFrame();
        board.audio.clear();
        if (field < start-1) continue;
        auto file = [&](std::string_view extension) {return output / (std::to_string(field)+std::string(extension));};
        cps2recomp::NativeVideo::FrameData frame;
        if (!board.nativeVideo.LastFrame(frame)) continue;
        if (meterSpent < 0 && board.Read16(0xff84be) < 144) meterSpent = int(field);
        if (knockout < 0 && health && board.Read8(health) == 255) knockout = int(field);
        if (cps2recomp::native_video::SuperFinishBackdrop(frame.layers[111])) {
            ++finishFrames;
            // Compare all effect-only pixels with the original 384-dot plate.
            // The standard display path keeps the same sampled animation.
            if (wide) {
                auto plate = frame;
                plate.options.layerMask = 8;
                std::vector<uint32_t> actual(512 * 224), expected(384 * 224);
                cps2recomp::NativeVideo::DrawFrame(plate, actual.data(), 512);
                plate.options.side = 0;
                plate.options.scroll[2] = 0;
                cps2recomp::NativeVideo::DrawFrame(plate, expected.data(), 384);
                for (unsigned y = 0; y < 224; ++y) for (unsigned x = 0; x < 512; ++x) {
                    if (actual[y * 512 + x] != expected[(28 + y * 3 / 4) * 384 + x * 3 / 4])
                        throw std::runtime_error("The finish effect plate splits or samples stage artwork");
                }
            }
        }
        if ((field-start)%5 != 0 || field>start+150) continue;
        const unsigned width = 384 + 2 * frame.options.side;
        std::vector<uint32_t> pixels(width * 224);
        cps2recomp::NativeVideo::DrawFrame(frame, pixels.data(), width);
        std::ofstream ppm(file(".ppm"), std::ios::binary);
        ppm << "P6\n" << width << " 224\n255\n";
        for (const auto px : pixels) {
            const char rgb[]{char(px), char(px >> 8), char(px >> 16)};
            ppm.write(rgb, 3);
        }
        if (health && (field-start)%10==0) {
            const int state[]{board.Read16(0xff82a0), board.Read16(0xff82c4), board.Read16(0xff82c6), int(stage)};
            alpha::publicity::review::record(file(".graphics"), frame, state);
        }
    }
    if (meterSpent < 0 || (health && (knockout < 0 || finishFrames < 30)) || (!health && finishFrames) ||
        board.cpu.interpreted || board.soundCpu.interpreted) return 1;
    std::cout << "Super gauge consumed at " << meterSpent << ", knockout at " << knockout
              << ", effect played for " << finishFrames << " fields, interpreted instructions 0/0\n";
    return 0;
} catch (const std::exception& e) {std::cerr << e.what() << '\n'; return 1;}
