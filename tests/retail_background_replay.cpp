#include "../src/scene_composition.h"
#include "../src/wide_rules.h"
#include <sodium.h>

#include <array>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>

namespace {
using Path = std::filesystem::path;
using Pads = rhk::net::Pads;

std::map<unsigned, Pads> readInputs(const Path& path) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("Input replay is missing");
    std::map<unsigned, Pads> inputs;
    std::string line;
    while (std::getline(file, line)) {
        std::istringstream row(line);
        unsigned tick;
        Pads pads{};
        if (row >> tick >> std::hex >> pads.p1 >> pads.p2) inputs.emplace(tick, pads);
    }
    return inputs;
}

void writePicture(const Path& path, const alpha::SceneFrame& canvas) {
    std::ofstream file(path, std::ios::binary);
    file << "P6\n" << canvas.width << ' ' << canvas.height << "\n255\n";
    for (const auto value : canvas.pixels) {
        const char pixel[]{char(value), char(value >> 8), char(value >> 16)};
        file.write(pixel, sizeof(pixel));
    }
    if (!file) throw std::runtime_error("Stage frame write failed");
}

bool combat(alpha::NativeGame& game) {
    auto& board = game.machine();
    const auto& title = game.data();
    const bool olderBoard = title.alpha1 || title.alpha2Family();
    const int part = olderBoard ? 4 : 6;
    return board.Read16(0xff8000) == 2 && board.Read16(0xff8004) == 4 &&
           board.Read16(0xff8008) == part && board.Read16(0xff800c) >= (olderBoard ? 2 : 4);
}

void trace(unsigned field, alpha::NativeGame& game) {
    auto& board = game.machine();
    const auto stageAddress = game.data().alpha1 ? 0xffae00 : 0xff8100;
    std::cout << field << ' ' << board.Read16(0xff8000) << ' ' << board.Read16(0xff8004) << ' '
              << board.Read16(0xff8008) << ' ' << board.Read16(0xff800c) << ' '
              << board.Read16(stageAddress) / 2 << ' ' << board.Read16(0xff82a2) << ' '
              << board.Read16(0xff82c4) << ' ' << board.Read16(0xff82c6) << ' '
              << board.Read16(0xff4314) / 2 << ' ' << board.Read16(0xff8174) / 2 << ' '
              << unsigned(board.Read8(0xff80a8)) << '\n';
    if (game.data().hyper && std::getenv("ALPHA_AUDIT_HYPER_TRACE"))
        std::cout << "HYPER_SELECTION " << field << ' ' << unsigned(board.Read8(0xffc201)) << ' '
                  << unsigned(board.Read8(0xff8503)) << ' ' << unsigned(board.Read8(0xff8903)) << ' '
                  << board.Read16(0xff800e) << ' ' << board.Read16(0xffc216) << ' '
                  << board.Read16(0xffc218) << ' ' << board.Read16(0xff4314) << ' '
                  << unsigned(board.Read8(0xfffe10)) << ' ' << unsigned(board.Read8(0xfffe11)) << '\n';
}
}

int main(int argc, char** argv) try {
    if ((argc != 5 && argc != 6) || sodium_init() < 0) return 2;
    const auto assets = std::make_shared<alpha::Assets>(argv[1]);
    const auto inputs = readInputs(argv[2]);
    const Path output = argv[3];
    const unsigned fields = std::stoul(argv[4]);
    const int target = argc == 6 ? std::stoi(argv[5]) : -1;
    const bool sweep = std::getenv("ALPHA_AUDIT_STAGE_SWEEP") != nullptr;
    const bool recordTravel = std::getenv("ALPHA_AUDIT_STAGE_TRAVEL") != nullptr;
    const bool verifySilence = std::getenv("ALPHA_AUDIT_REQUIRE_SILENCE") != nullptr;
    const bool captureOpening = std::getenv("ALPHA_AUDIT_HYPER_OPENING") != nullptr;
    if (verifySilence && (!assets->hyper || std::filesystem::exists(assets->hyperAudioDirectory)))
        throw std::runtime_error("Expected a HYPER installation without audio files");
    std::filesystem::create_directories(output);
    alpha::NativeGame game(assets);
    alpha::WideScene scene;
    unsigned silentFields = 0;
    const auto advance = [&](Pads pads, bool draw = false) {
        const auto output = draw ? scene.step(game, pads) : game.step(pads);
        if (!verifySilence) return;
        if (output.audio.size() < 1608 || output.audio.size() > 1610 ||
            std::any_of(output.audio.begin(), output.audio.end(), [](auto sample) { return sample != 0; }))
            throw std::runtime_error("Silent HYPER playback changed its stereo frame timing");
        ++silentFields;
    };
    game.wideGameplay(true);
    game.machine().drawing = false;
    if (const char* layer = std::getenv("ALPHA_AUDIT_LAYER_MASK"))
        game.machine().video.layerMask = std::stoul(layer);
    Pads held{};
    int minimum = 32767, maximum = -1, middle = 32767;
    unsigned screenshots = 0;
    unsigned liveFields = 0;
    bool selected = false;
    std::set<int> recordedCamera;
    std::map<std::string, unsigned> openingFrames;
    for (unsigned field = 0; field < fields; ++field) {
        if (const auto found = inputs.find(field); found != inputs.end()) held = found->second;
        auto& board = game.machine();
        const unsigned stageAddress = assets->alpha1 ? 0xffae00 : 0xff8100;
        if (target >= 0 && field >= 160 && !selected && board.Read16(0xff8000) == 2 &&
            board.Read16(0xff8004) == 4 && board.Read16(0xff8008) == 0) {
            // Set the pending scene before the game builds the battle records.
            // HYPER can replace the menu preview with a matchup-specific stage
            // on the transition, so use the value consumed by the loader.
            if (!assets->alpha1 && !assets->alpha2Family())
                board.Write16(0xff8174, uint16_t(target * 2));
            board.Write16(stageAddress, uint16_t(target * 2));
            selected = true;
        }
        if (!combat(game)) {
            std::string mark;
            if (captureOpening && assets->hyper) {
                const auto main = board.Read16(0xff8000);
                const auto step = board.Read16(0xff8004);
                const auto part = board.Read16(0xff8008);
                if ((main == 4 && step == 0) || ((main == 0x10 || main == 0x28) && step == 12))
                    mark = "title";
                if (main == 2 && step == 2) mark = "select";
                if (main == 2 && step == 4 && part == 2) mark = "versus";
                if (main == 2 && step == 4 && part == 4) mark = "transition";
            }
            // Capture several animation phases without sampling every field.
            const bool capture = !mark.empty() && (++openingFrames[mark] % 12 == 0) && openingFrames[mark] <= 144;
            board.drawing = capture;
            advance(held, capture);
            board.drawing = false;
            if (capture)
                writePicture(output / (mark + "-" + std::to_string(field) + ".ppm"), scene.picture());
            trace(field, game);
            continue;
        }
        if (target >= 0 && (!selected || board.Read16(stageAddress) != unsigned(target * 2)))
            throw std::runtime_error("The original stage loader did not select the requested route");
        // Some MAX stage intros still hold the camera during the fight
        // banner, even though the battle state has already been entered.
        const unsigned introDelay = assets->hyperMax ? 250 : 0;
        if (++liveFields < 150 + introDelay) {
            advance(held);
            trace(field, game);
            continue;
        }
        const int current = board.Read16(0xff82a2);
        const int lo = board.Read16(0xff82c4), hi = board.Read16(0xff82c6);
        if (sweep && hi > lo) {
            // The debug sweep moves both actors through the existing collision
            // and camera code. It leaves the camera and its limits in retail RAM
            // under the game's control, including the normal widescreen hooks.
            const int stage = board.Read16(stageAddress) / 2;
            const bool classicHyper = alpha::arena::usesHyperArenas(board.cpu,stage,assets->hyper);
            const auto bounds = alpha::arena::cameraBounds(board.cpu, 0xff8280,
                alpha::arena::battleTravel(stage, assets->alpha2Family(), assets->alpha1, classicHyper));
            const int middleCamera = (bounds.first + bounds.second) / 2;
            const unsigned sweepField = liveFields - introDelay;
            const unsigned pose = sweepField < 325 ? 0u : sweepField < 465 ? 1u : 2u;
            const std::array camera{middleCamera, bounds.first, bounds.second};
            const std::array labels{"center", "left", "right"};
            const std::array captureField{310u, 450u, 590u};
            // Keep the fighters legible in the evidence while driving the
            // camera past its tracking threshold at either end.
            const int left = bounds.first - alpha::arena::side;
            const int right = bounds.second + alpha::arena::width - alpha::arena::side;
            // At center, separate both fighters past the original tracking
            // threshold so their midpoint sets the camera exactly.
            const int x1 = pose == 1 ? left + 48 : pose == 2 ? right - 160 : middleCamera + 64;
            const int x2 = pose == 1 ? left + 160 : pose == 2 ? right - 48 : middleCamera + 320;
            for (auto [address, requested] : {std::pair{0xff8412u, x1}, std::pair{0xff8812u, x2}}) {
                const int position = board.Read16(address);
                board.Write16(address, uint16_t(position + std::clamp(requested - position, -8, 8)));
            }
            const bool capture = sweepField == captureField[pose];
            const bool recordPosition = recordTravel && !recordedCamera.contains(current);
            board.drawing = capture || recordPosition;
            advance({}, board.drawing);
            board.drawing = false;
            trace(field, game);
            if (recordPosition && scene.stageLines() == alpha::sourceHeight) {
                const int actual = board.Read16(0xff82a2);
                if (recordedCamera.insert(actual).second)
                    writePicture(output / ("camera-" + std::to_string(actual) + ".ppm"), scene.picture());
            }
            if (capture && scene.stageLines() == alpha::sourceHeight) {
                const int actual = board.Read16(0xff82a2);
                std::cout << "CAMERA_POSITION " << labels[pose] << " actual=" << actual
                          << " expected=" << camera[pose] << " stage=" << board.Read16(stageAddress) / 2 << '\n';
                if (std::getenv("ALPHA_AUDIT_SCROLL_REGISTERS"))
                    std::cout << "SCROLL_REGISTERS " << labels[pose] << ' ' << board.cpsA[6]
                              << ' ' << board.cpsA[8] << ' ' << board.cpsA[10] << '\n';
                writePicture(output / (std::string(labels[pose]) + ".ppm"), scene.picture());
                ++screenshots;
                minimum = std::min(minimum, actual);
                maximum = std::max(maximum, actual);
            }
            if (sweepField >= captureField.back()) break;
            continue;
        }
        const int distance = std::abs(current - (lo + hi) / 2);
        const bool left = current < minimum, right = current > maximum, center = distance < middle;
        if (!left && !right && !center) {
            advance(held);
            trace(field, game);
            continue;
        }
        board.drawing = true;
        advance(held, true);
        board.drawing = false;
        trace(field, game);
        if (scene.stageLines() != alpha::sourceHeight) continue;
        if (left) { minimum = current; writePicture(output / "left.ppm", scene.picture()); }
        if (right) { maximum = current; writePicture(output / "right.ppm", scene.picture()); }
        if (center) { middle = distance; writePicture(output / "center.ppm", scene.picture()); }
        ++screenshots;
    }
    const auto& board = game.machine();
    if (board.cpu.interpreted || board.soundCpu.interpreted) throw std::runtime_error("Non-native stage execution");
    if (!screenshots || (sweep && screenshots != 3))
        throw std::runtime_error("Replay did not complete the requested stage views");
    if (verifySilence) std::cout << "HYPER_SILENT_BATTLE " << assets->key() << " fields=" << silentFields << '\n';
    std::cout << "RETAIL_STAGE_REPLAY captures=" << screenshots << " left=" << minimum << " right=" << maximum << '\n';
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
