#include "../src/publicity/game_data.h"
#include "../src/publicity/widescreen.h"
#include "publicity_graphics_record.h"
#include <array>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <tuple>

namespace {
using SpriteCell = std::tuple<uint32_t, int, bool, bool>;
using SpritePose = std::vector<SpriteCell>;
using PosePositions = std::vector<int>;
using FighterPoses = std::array<std::map<SpritePose, PosePositions>, 2>;

// A complete original sprite pose must translate as one piece. Comparing each
// tile's offset catches a collapsed torso even when the head and legs keep the
// whole fighter's bounding box inside the viewport.
void checkFighterTiles(const cps2recomp::NativeVideo::FrameData& frame,
                       FighterPoses& centerPoses, bool atCenter) {
    for (size_t fighter = 0; fighter < centerPoses.size(); ++fighter) {
        std::vector<std::pair<SpriteCell, int>> cells;
        const unsigned palette = fighter == 0 ? 0 : 8;
        for (const auto& tile : frame.raster->Tiles()) {
            if ((tile.attributes & 31u) != palette || tile.entryTile >= 0xb000 || tile.hidden) continue;
            cells.emplace_back(SpriteCell{tile.tile, tile.y, tile.flipX, tile.flipY}, tile.x - tile.shift);
        }
        if (cells.empty()) throw std::runtime_error("A fighter is missing from the original object list");
        std::sort(cells.begin(), cells.end());
        SpritePose pose;
        PosePositions positions;
        const int anchor = cells.front().second;
        for (const auto& [cell, x] : cells) {
            pose.push_back(cell);
            positions.push_back(x - anchor);
        }
        if (atCenter) centerPoses[fighter].try_emplace(pose, positions);
        const auto original = centerPoses[fighter].find(pose);
        if (original == centerPoses[fighter].end())
            throw std::runtime_error("The edge capture has no matching original idle pose at center");
        if (original->second != positions)
            throw std::runtime_error(std::string(fighter == 0 ? "Ryu" : "Ken") +
                                     " sprite tiles moved relative to each other");
    }
}

// Check actual opaque dots in the fighter tiles before the viewport clips
// them. A normal screenshot cannot distinguish a clipped dot from an empty
// part of a tile at the window edge.
void checkFighterBounds(const cps2recomp::NativeVideo::FrameData& frame,
                        const std::vector<uint8_t>& graphics) {
    struct Span {
        int first = std::numeric_limits<int>::max();
        int last = std::numeric_limits<int>::min();
    };
    std::array<Span, 16> palette{};
    for (const auto& tile : frame.raster->Tiles()) {
        const auto colour = unsigned(tile.attributes & 31u);
        if (colour >= palette.size() || tile.entryTile >= 0xb000 || tile.hidden) continue;
        const size_t offset = size_t(tile.tile) * 128;
        if (offset > graphics.size() || graphics.size() - offset < 128) continue;
        for (int x = 0; x < 16; ++x) {
            const int bit = 7 - (x & 7);
            bool opaque = false;
            for (int y = 0; y < 16; ++y) {
                const uint8_t* row = graphics.data() + offset + y * 8 + (x / 8) * 4;
                if (((row[0] & row[1] & row[2] & row[3]) >> bit & 1u) == 0) {
                    opaque = true;
                    break;
                }
            }
            if (!opaque) continue;
            const int screen = tile.x + int(frame.options.side) - 64 - tile.shift +
                               (tile.flipX ? 15 - x : x);
            palette[colour].first = std::min(palette[colour].first, screen);
            palette[colour].last = std::max(palette[colour].last, screen);
        }
    }
    for (unsigned i = 0; i < palette.size(); ++i) {
        const auto span = palette[i];
        if (span.first <= span.last)
            std::cout << " palette" << i << '=' << span.first << ".." << span.last;
    }
    std::cout << '\n';
    const auto ryu = palette[0], ken = palette[8];
    if (ryu.first > ryu.last || ken.first > ken.last)
        throw std::runtime_error("The original Ryu and Ken sprite tiles are missing");
    if (ryu.first < 0 || ken.first < 0 || ryu.last >= 512 || ken.last >= 512)
        throw std::runtime_error("A fighter sprite extends past the widescreen viewport");
    if (ryu.last >= ken.first && ken.last >= ryu.first)
        throw std::runtime_error("Fighters obscure each other in the stage capture");
}
}

int main(int argc,char** argv) try {
    if (argc != 5) return 2;
    const auto stage = unsigned(std::stoul(argv[2]));
    if (stage >= std::size(alpha::publicity::viewport::stageEnds)) return 2;
    const bool japan = std::string_view(argv[3]) == "japan";
    const std::filesystem::path output = argv[4];
    std::filesystem::create_directories(output);
    auto rom = alpha::publicity::load(argv[1], japan);
    cps2recomp::Machine board(rom);
    board.cpuMode = cps2recomp::M68K::Mode::Native;
    board.soundMode = cps2recomp::Z80::Mode::Native;
    board.ownPicture = false;
    board.Reset();
    board.nativeVideo.recording = true;
    alpha::publicity::Widescreen widescreen;
    FighterPoses centerPoses;
    const std::array captures{std::pair{3379u, "center"}, std::pair{4280u, "left"}, std::pair{5300u, "right"}};
    for (unsigned field = 0; field <= 5300; ++field) {
        unsigned pad = 0;
        if (field >= 2100 && field < 2110) pad = 1 << 10;
        if ((field >= 2300 && field < 2310) || (field >= 2500 && field < 2510)) pad = 1 << 4;
        if (field >= 3380 && field < 4160) pad = 1 << 1;
        if (field >= 4300 && field < 5140) pad = 1 << 0;
        board.players[0] = board.players[1] = pad;
        if (field >= 4160 && field < 4178) board.players[1] = 1 << 0;
        if (field >= 5140 && field < 5158) board.players[0] = 1 << 1;
        if (field >= 2800 && field < 3300 && field % 60 < 10)
            board.players[0] = (1 << 4) | (1 << 7);
        if (field >= 2500 && field <= 2950) board.Write16(0xffae00, uint16_t(stage * 2));
        const auto capture = std::find_if(captures.begin(), captures.end(), [field](const auto& row){
            return row.first == field;
        });
        widescreen.beforeFrame(board, true);
        board.RunFrame();
        board.audio.clear();
        const bool sampleCenter = field >= 3320 && field <= 3379;
        if (!sampleCenter && capture == captures.end()) continue;
        cps2recomp::NativeVideo::FrameData frame;
        const bool recorded = board.nativeVideo.LastFrame(frame);
        if (board.Read16(0xff8000) != 2 || board.Read16(0xff8004) != 4 ||
            board.Read16(0xffae00) != stage * 2 || !recorded || frame.options.side != 64) {
            std::cerr << "field=" << field << " scene=" << board.Read16(0xff8000) << '/'
                      << board.Read16(0xff8004) << '/' << board.Read16(0xff8008)
                      << " stage=" << board.Read16(0xffae00) / 2 << " recorded=" << recorded
                      << " side=" << (recorded ? frame.options.side : 0) << '\n';
            throw std::runtime_error("The CP Changer replay did not reach the selected widescreen stage");
        }
        if (sampleCenter) checkFighterTiles(frame, centerPoses, true);
        if (capture == captures.end()) continue;
        if (!sampleCenter) checkFighterTiles(frame, centerPoses, false);
        const int cameraState[] = {board.Read16(0xff82a0), board.Read16(0xff82c4),
                                   board.Read16(0xff82c6), static_cast<int>(stage)};
        alpha::publicity::review::record(output/(std::string(capture->second)+".graphics"), frame, cameraState);
        auto dst = output/(std::string(capture->second)+".ppm");
        std::ofstream image(dst, std::ios::binary);
        image << "P6\n512 224\n255\n";
        std::vector<uint32_t> pixels(512 * 224);
        cps2recomp::NativeVideo::DrawFrame(frame, pixels.data(), 512);
        for (const auto pixel : pixels) {
            const char rgb[]{char(pixel), char(pixel >> 8), char(pixel >> 16)};
            image.write(rgb, sizeof(rgb));
        }
        if (!image) throw std::runtime_error("The CP Changer capture could not be written");
        std::cout << capture->second << ' ' << board.Read16(0xff82a0) << ' '
                  << board.Read16(0xff82c4) << ' ' << board.Read16(0xff82c6)
                  << " actor1=" << board.Read16(0xff8410) << " actor2=" << board.Read16(0xff8810)
                  << " origin=" << board.Read16(0xff8290)
                  << " half=" << board.Read16(0xff852a) << '/' << board.Read16(0xff892a)
                  << " sprite_tiles=matched";
        checkFighterBounds(frame, rom.graphics);
        const auto ends = alpha::publicity::viewport::stageEnds[stage];
        const int minimum = board.Read16(0xff82c4) + 64 + ends.left;
        const int maximum = board.Read16(0xff82c6) - 64 - ends.right;
        const std::string_view pose = capture->second;
        const int target = pose == "left" ? minimum : pose == "right" ? maximum : (minimum + maximum) / 2;
        if (board.Read16(0xff82a0) != target)
            throw std::runtime_error("Capture missed the original wide camera stop");
    }
    if (board.cpu.interpreted || board.soundCpu.interpreted)
        throw std::runtime_error("CP Changer replay left native execution");
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
