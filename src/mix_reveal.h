#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace alpha {
class MixReveal {
    static constexpr uint64_t tapWindow = 1'500'000'000;
    static constexpr double duration = .40;
    uint64_t firstTap = 0, device = 0;
    unsigned taps = 0;
    double elapsed = duration;
    bool mix = false;
public:
    void cancelTaps() { taps = 0; }
    bool flipping() const { return elapsed < duration; }
    bool mixFace() const { return mix != (flipping() && elapsed >= duration / 2); }
    bool mixSelected() const { return mix && !flipping(); }
    void startTap(uint64_t source, uint64_t now) {
        if (flipping()) return;
        if (taps == 0 || device != source || now < firstTap || now - firstTap > tapWindow) {
            firstTap = now;
            device = source;
            taps = 0;
        }
        if (++taps == 3) {
            elapsed = 0;
            cancelTaps();
        }
    }
    void update(double seconds) {
        if (!flipping()) return;
        elapsed = std::min(duration, elapsed + std::max(0., seconds));
        if (!flipping()) mix = !mix;
    }
    float horizontalScale() const {
        if (!flipping()) return 1.f;
        return static_cast<float>(std::abs(std::cos(std::numbers::pi * elapsed / duration)));
    }
};
}
