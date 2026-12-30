#pragma once
#include <cstdint>
namespace cps2recomp {
// A current, synchronous MIX scanout only. No per-match cache or mutable
// animation counter. The same restored field produces the same scroll.
struct MixKnockout {
    const void* video;
    uint64_t frame;
    inline static thread_local const MixKnockout* active=nullptr;
    struct Bind {
        const MixKnockout* previous=active;
        explicit Bind(const MixKnockout& scope) { active=&scope; }
        ~Bind() { active=previous; }
        Bind(const Bind&)=delete;
        Bind& operator=(const Bind&)=delete;
    };
};
}
