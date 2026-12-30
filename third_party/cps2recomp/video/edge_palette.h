// Presentation-only pairing for scenes whose two edges share a palette.
// The pointer lives only during a synchronous RenderLine call. The board's
// palette, saved state and subsequent object and HUD passes are untouched.
#pragma once
#include <array>
#include <cstdint>
namespace cps2recomp {
struct EdgePalette {
    const void* video;
    unsigned base, width;
    std::array<uint16_t,15> original{}, alternate{};
    inline static thread_local const EdgePalette* active=nullptr;
    struct Bind {
        const EdgePalette* previous=active;
        explicit Bind(const EdgePalette& next){active=&next;}
        ~Bind(){active=previous;}
        Bind(const Bind&)=delete;
        Bind& operator=(const Bind&)=delete;
    };
};
}
