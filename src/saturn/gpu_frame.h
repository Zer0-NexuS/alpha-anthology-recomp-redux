#pragma once
extern "C" {
#include "vulkan_renderer.h"
}
#include <array>
#include <cstdint>
#include <vector>
namespace alpha::saturn {
static_assert(sizeof(saturn_vk_vdp1_op)==25*sizeof(std::uint32_t));
/* Immutable GPU inputs, never an RGBA frame rendered by the CPU. Materials
 * belong to their draw-time submission, including later VRAM replacement. */
struct GpuBatch {
 enum class Kind{Draw,RestoreNativeFromSource};
 Kind kind=Kind::Draw;
 struct Patch {unsigned offset;std::vector<std::uint8_t> bytes;};
 std::vector<Patch> material;
 std::vector<saturn_vk_vdp1_op> source,native;
 std::array<std::uint32_t,4> restoreGeometry{};
};
struct GpuFrame {
 std::array<std::uint32_t,800> params{};
 std::vector<std::uint8_t> backgrounds,palette;
 std::vector<GpuBatch> batches;
 std::uint64_t field=0,cycles=0;
 unsigned width=512,height=224;
 std::uint32_t sceneKey=0; // Read-only diagnostic identity, never a GPU register.
 bool readback=false;
 bool present=true;
 std::vector<std::uint32_t> feedback;
};
}
