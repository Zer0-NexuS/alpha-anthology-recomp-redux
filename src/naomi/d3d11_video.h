#pragma once
#include "draw_packet.h"
#include "render_mode.h"
#include "../gpu/encoded_upload.h"
#include <memory>
struct SDL_Renderer;struct SDL_FRect;
namespace alpha::naomi {
struct VideoTimings {std::uint64_t upload_ns=0,dispatch_ns=0,feedback_ns=0,display_ns=0;};
class D3D11Video {
    struct Impl;std::unique_ptr<Impl> impl_;
public:
    explicit D3D11Video(SDL_Renderer*);
    ~D3D11Video();
    D3D11Video(const D3D11Video&)=delete;
    std::vector<std::uint32_t> submit(const DrawPacket&);
    void setRenderMode(RenderMode);
    bool configureFrameQueue(unsigned maximumFrames);
    void setIncrementalVideoUploads(bool);
    alpha::gpu::UploadStats lastVideoUpload()const;
    VideoTimings lastTimings()const;
    void draw(const SDL_FRect&,unsigned filterFlags);
    std::vector<std::uint32_t> readNative();
};
}
