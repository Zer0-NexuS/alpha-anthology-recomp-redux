#pragma once
#include "draw_packet.h"
#include <memory>
#include <span>
#include <vector>
struct SDL_Renderer;struct SDL_FRect;
namespace alpha::max {
class D3D11Renderer {
 struct Impl;std::unique_ptr<Impl> impl_;
public:
 explicit D3D11Renderer(SDL_Renderer*);~D3D11Renderer();
 D3D11Renderer(const D3D11Renderer&)=delete;
 void submit(const DrawPacket&);
 void draw(std::uint32_t target,unsigned x,unsigned y,unsigned width,unsigned height,const SDL_FRect&,unsigned filterFlags);
 std::vector<std::uint32_t> readNative(std::uint32_t target);
 std::vector<std::uint32_t> readEncoded(std::uint32_t target);
};
}
