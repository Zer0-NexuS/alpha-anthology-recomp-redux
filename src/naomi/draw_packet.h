#pragma once
#include "dream/render/display_list.h"
#include "dream/render/framebuffer.h"
#include "../gpu/prepared_encoded_upload.h"
#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace alpha::naomi {
// Native geometry and encoded resources. A command is one triangle; texture
// addressing, palette lookup, shading and pixel writes belong to the GPU.
using DrawCommand=std::array<std::uint32_t,40>;
struct DrawPacket {
    unsigned width=0,height=0;
    dream::render::FramebufferInfo destination;
    std::vector<DrawCommand> commands;
    std::vector<std::uint32_t> tiles,video_memory;
    std::array<std::uint32_t,2048> registers{};
    alpha::gpu::PreparedEncodedUpload prepared_video;
    std::uint64_t resource_prepare_ns=0,geometry_prepare_ns=0;
    const void* videoData()const{return prepared_video?static_cast<const void*>(prepared_video.bytes.data()):video_memory.data();}
    std::size_t videoBytes()const{return prepared_video?prepared_video.bytes.size():video_memory.size()*4;}
};
std::vector<DrawCommand> prepare_geometry(const dream::render::Frame&,unsigned width,unsigned height);
std::vector<std::uint32_t> prepare_tiles(std::span<const DrawCommand>,unsigned width,unsigned height);
// Remap native triangle geometry before rasterization, retaining original
// texture/palette resources, UVs, depth, colours and ordering.
std::vector<DrawCommand> prepare_full224_geometry(std::span<const DrawCommand>);
}
