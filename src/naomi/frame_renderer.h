#pragma once
#include "dream/render/vk/offscreen.h"
#include "dream/runtime/mem/dc_memory.h"
#include "dream/runtime/pvr/core.h"
#include <string>

namespace alpha::naomi {
// Direct native TA -> Vulkan -> guest framebuffer path. No emulated CPU or
// intermediary presentation backend. Diagnostic output is captured separately.
class FrameRenderer {
public:
    FrameRenderer(dream::pvr::Core& pvr,dream::mem::DcMemory& memory,std::string output);
    void render(const std::vector<std::uint32_t>& stream);
    void save() const;
    std::uint64_t frames=0;
private:
    dream::pvr::Core& pvr_;
    dream::mem::DcMemory& memory_;
    std::string output_;
    dream::render::vk::Context context_;
    dream::render::vk::Offscreen target_;
    dream::render::vk::Renderer renderer_;
};
}
