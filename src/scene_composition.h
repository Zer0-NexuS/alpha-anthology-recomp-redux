#pragma once
#include "native_game.h"
#include "video_geometry.h"
#include "hyper_max_health_hud.h"

namespace alpha {
bool UsesAuthenticIntro(const NativeGame &);
struct SceneFrame { int width=0,height=0;std::vector<uint32_t> pixels; };
// Records composition at the original raster time, preserving palette and
// row-scroll changes. Only presentation buffers and callbacks are modified.
class WideScene {
    SceneFrame frame{wideWidth,wideHeight,std::vector<uint32_t>(widePixels)};
    std::vector<uint32_t> panel=std::vector<uint32_t>(widePixels);
    std::array<uint32_t,sourceWidth*hyper_max_hud::rows> authenticHealth{};
    bool composedCombat=false;
    bool authenticIntro=false;
    bool grassShot=false;
    std::vector<uint32_t> grassPlate=std::vector<uint32_t>(sourcePixels);
    unsigned nativeStageLines=0;
    unsigned nativeMenuLines=0;
    std::array<bool,sourceHeight> nativeMenuRows{};
    std::array<bool,sourceHeight> shiftedMenuRows{};
    void line(NativeGame &,int);
public:
    // Optional read-only raster review is used by private capture tests.
    // Player calls leave it empty and perform no additional drawing.
    rhk::net::Output step(NativeGame &,rhk::net::Pads,const std::function<void(int)> &review={});
    bool originalIntro() const { return authenticIntro; }
    const SceneFrame &picture() const { return frame; }
    const std::vector<uint32_t> &hudPixels() const { return panel; }
    const auto &authenticHealthPixels() const { return authenticHealth; }
    unsigned stageLines() const { return nativeStageLines; }
    unsigned menuLines() const { return nativeMenuLines; }
    bool menuRow(unsigned row) const { return row<sourceHeight&&nativeMenuRows[row]; }
    bool shiftedMenuRow(unsigned row) const { return row<sourceHeight&&shiftedMenuRows[row]; }
};
std::vector<uint32_t> ReadAuthenticFrame(const NativeGame &, const WideScene *scene = nullptr);
std::vector<uint32_t> ReadMixFrame(const NativeGame &);
}
