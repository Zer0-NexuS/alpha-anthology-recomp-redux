#pragma once
#include "gpu_protocol.h"
#include <vector>
namespace alpha::max {
struct TexturePatch {
 std::uint32_t sourceTarget=0,guestAddress=0,textureOffset=0,bytes=0;
};
struct DrawPacket {
 std::uint32_t target=0;unsigned width=0,height=0,stride=0,format=0;
 std::vector<DrawCommand> commands;
 std::vector<std::uint32_t> textures,palettes,tiles;
 std::vector<TexturePatch> texturePatches;
 // Explicit CPU writes initialize encoded memory. Unpacking stays on the GPU.
 std::vector<std::uint32_t> initialEncoded;
 // Independent diagnostics can seed native packed-pixel and depth values.
 std::vector<std::uint32_t> initialPixels,initialDepth;
};
}
