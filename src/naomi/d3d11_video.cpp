#include "d3d11_video.h"
#include "shaders/precompiled.h"
#include "../gpu/d3d11_presentation.h"
#include <array>
#include <chrono>
#include <cstdio>

namespace alpha::naomi {
using Microsoft::WRL::ComPtr;
using namespace alpha::gpu;
struct D3D11Video::Impl {
    SDL_Renderer* renderer;HardwareDevice hardware;D3D11Presentation presentation;
    DWORD owner=GetCurrentThreadId();
    ComPtr<ID3D11ComputeShader> raster,resolve,encode;
    ComPtr<ID3D11Buffer> constants;
    ComPtr<ID3D11Buffer> exportStaging;unsigned exportCapacity=0;
    StructuredBuffer commands,video_memory,registers,tiles,pixels,depth,encoded;
    RgbaSurface scene;unsigned width=0,height=0,nativeWidth=0,nativeHeight=0;std::uint64_t revision=0;
    RenderMode mode=RenderMode::Original;bool displayDirty=false;
    std::vector<DrawCommand> lastCommands;std::vector<std::uint32_t> lastTiles;unsigned videoMask=0;
    bool incrementalVideo=false;EncodedUploadCache videoCache;PreparedUploadState preparedUploads;UploadStats lastUpload;VideoTimings timings;
    explicit Impl(SDL_Renderer* r):renderer(r),hardware(hardwareDevice(r)),presentation(r,hardware.device.Get(),hardware.context.Get()) {
        auto program=[&](auto& bytes,auto& output,const char* name){requireD3D(hardware.device->CreateComputeShader(bytes,sizeof(bytes),nullptr,&output),name);};
        program(precompiled::draw,raster,"Create NAOMI GPU raster program");
        program(precompiled::resolve,resolve,"Create NAOMI GPU resolve program");
        program(precompiled::encode,encode,"Create NAOMI GPU memory export program");
        D3D11_BUFFER_DESC desc{};desc.ByteWidth=16;desc.Usage=D3D11_USAGE_DEFAULT;desc.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        requireD3D(hardware.device->CreateBuffer(&desc,nullptr,&constants),"Create NAOMI GPU constants");
        std::fprintf(stderr,"NAOMI_GPU backend=Direct3D11 hardware=true adapter=%s cpu_texture_decode=false cpu_pixel_raster=false\n",hardware.name.c_str());
    }
    void begin(){if(GetCurrentThreadId()!=owner)throw std::runtime_error("NAOMI GPU calls require window-thread ownership");if(!SDL_FlushRenderer(renderer))throw std::runtime_error(SDL_GetError());unbindCompute(hardware.context.Get());}
    void set(const std::array<std::uint32_t,4>& words){hardware.context->UpdateSubresource(constants.Get(),0,nullptr,words.data(),0,0);auto* cb=constants.Get();hardware.context->CSSetConstantBuffers(0,1,&cb);}
    std::vector<std::uint32_t> feedback(unsigned words){
        auto* context=hardware.context.Get();
        if(!words||words>encoded.capacity)throw std::runtime_error("Invalid NAOMI GPU feedback size");
        if(exportCapacity<words){
            exportStaging.Reset();exportCapacity=0;D3D11_BUFFER_DESC desc{};
            desc.ByteWidth=words*4;desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
            requireD3D(hardware.device->CreateBuffer(&desc,nullptr,&exportStaging),"Create NAOMI persistent feedback buffer");exportCapacity=words;
        }
        // Copy only the encoded target, retaining feedback for game reads. No
        // resource allocation or power-of-two padding transfer per frame.
        D3D11_BOX box{0,0,0,words*4,1,1};context->CopySubresourceRegion(exportStaging.Get(),0,0,0,0,encoded.data.Get(),0,&box);
        D3D11_MAPPED_SUBRESOURCE mapped{};requireD3D(context->Map(exportStaging.Get(),0,D3D11_MAP_READ,0,&mapped),"Read NAOMI GPU feedback");
        std::vector<std::uint32_t> out(words);std::memcpy(out.data(),mapped.pData,words*4);context->Unmap(exportStaging.Get(),0);return out;
    }
    void rasterize(std::span<const DrawCommand> geometry,std::span<const std::uint32_t> bins,unsigned w,unsigned h){
        auto* device=hardware.device.Get();auto* context=hardware.context.Get();const std::uint32_t zero=0;
        commands.upload(device,context,geometry.empty()?static_cast<const void*>(&zero):geometry.data(),geometry.empty()?1u:unsigned(geometry.size()*40));
        tiles.upload(device,context,bins.data(),unsigned(bins.size()));pixels.ensure(device,w*h,true);depth.ensure(device,w*h,true);
        ID3D11ShaderResourceView* reads[]={commands.read.Get(),video_memory.read.Get(),registers.read.Get(),tiles.read.Get()};
        ID3D11UnorderedAccessView* writes[]={pixels.write.Get(),depth.write.Get()};
        set({w,h,videoMask,0});context->CSSetShader(raster.Get(),nullptr,0);context->CSSetShaderResources(0,4,reads);context->CSSetUnorderedAccessViews(0,2,writes,nullptr);context->Dispatch((w+15)/16,(h+15)/16,1);unbindCompute(context);
    }
    void display(bool originalPixelsReady){
        auto* context=hardware.context.Get();width=nativeWidth;height=nativeHeight;
        if(mode==RenderMode::Full224&&nativeWidth==originalWidth&&nativeHeight==originalHeight){
            auto geometry=prepare_full224_geometry(lastCommands);auto bins=prepare_tiles(geometry,fullWidth,fullHeight);
            width=fullWidth;height=fullHeight;rasterize(geometry,bins,width,height);
        }else if(!originalPixelsReady)rasterize(lastCommands,lastTiles,width,height);
        scene.ensure(hardware.device.Get(),renderer,width,height,false);auto* read=pixels.read.Get();auto* write=scene.write.Get();
        set({width,height,0,0});context->CSSetShader(resolve.Get(),nullptr,0);context->CSSetShaderResources(0,1,&read);context->CSSetUnorderedAccessViews(0,1,&write,nullptr);context->Dispatch((width+7)/8,(height+7)/8,1);unbindCompute(context);++revision;displayDirty=false;
    }
    std::vector<std::uint32_t> submit(const DrawPacket& p){
        if(!p.width||!p.height||p.width>2048||p.height>1024||(p.videoBytes()!=8388608&&p.videoBytes()!=16777216)||p.commands.size()>65536||p.tiles.size()<((p.width+15)/16)*((p.height+15)/16)*2||p.destination.width!=p.width||p.destination.height!=p.height||unsigned(p.destination.format)>5)
            throw std::runtime_error("Invalid NAOMI GPU packet");
        begin();auto start=std::chrono::steady_clock::now();auto elapsed=[](auto a,auto b){return std::chrono::duration_cast<std::chrono::nanoseconds>(b-a).count();};auto* device=hardware.device.Get();auto* context=hardware.context.Get();nativeWidth=p.width;nativeHeight=p.height;videoMask=unsigned(p.videoBytes()-1);
        lastCommands=p.commands;lastTiles=p.tiles;
        if(incrementalVideo&&p.prepared_video){
            const auto words=unsigned(p.videoBytes()/4);
            if(video_memory.capacity<words||video_memory.writable)preparedUploads.invalidate();
            video_memory.ensure(device,words,false);videoCache.invalidate();
            lastUpload=preparedUploads.update(p.prepared_video,[&](unsigned first,unsigned count,const auto* data){
                D3D11_BOX range{first*4,0,0,(first+count)*4,1,1};
                context->UpdateSubresource(video_memory.data.Get(),0,&range,data,0,0);
            });
        }else if(incrementalVideo&&!p.prepared_video){
            preparedUploads.invalidate();
            const auto words=unsigned(p.video_memory.size());
            if(video_memory.capacity<words||video_memory.writable)videoCache.invalidate();
            video_memory.ensure(device,words,false);
            lastUpload=videoCache.update(p.video_memory,[&](unsigned first,unsigned count,const auto* data){
                D3D11_BOX range{first*4,0,0,(first+count)*4,1,1};
                context->UpdateSubresource(video_memory.data.Get(),0,&range,data,0,0);
            });
        }else{videoCache.invalidate();preparedUploads.invalidate();video_memory.upload(device,context,p.videoData(),unsigned(p.videoBytes()/4));lastUpload={p.videoBytes(),1};}
        registers.upload(device,context,p.registers.data(),unsigned(p.registers.size()));
        auto uploaded=std::chrono::steady_clock::now();timings.upload_ns=elapsed(start,uploaded);
        // Preserve original memory feedback exactly. The384x224 display pass
        // consumes triangles and encoded resources, never640x480 pixels.
        rasterize(lastCommands,lastTiles,p.width,p.height);
        const unsigned fmt=unsigned(p.destination.format),bpp=fmt==2?3:fmt==3?4:2,words=(p.width*p.height*bpp+3)/4;
        encoded.ensure(device,words,true);auto* read=pixels.read.Get();auto* exportView=encoded.write.Get();
        set({p.width,p.height,fmt,p.destination.alpha_threshold});context->CSSetShader(encode.Get(),nullptr,0);context->CSSetShaderResources(0,1,&read);context->CSSetUnorderedAccessViews(0,1,&exportView,nullptr);context->Dispatch((words+63)/64,1,1);unbindCompute(context);
        // Read game-visible feedback before display-only work. Mapping the
        // staging buffer after Full224/resolve needlessly waited for those
        // later commands too, extending the ordered game worker's critical path.
        auto dispatched=std::chrono::steady_clock::now();timings.dispatch_ns=elapsed(uploaded,dispatched);
        auto result=feedback(words);auto readback=std::chrono::steady_clock::now();timings.feedback_ns=elapsed(dispatched,readback);
        display(true);timings.display_ns=elapsed(readback,std::chrono::steady_clock::now());return result;
    }
};
D3D11Video::D3D11Video(SDL_Renderer* r):impl_(std::make_unique<Impl>(r)){}
D3D11Video::~D3D11Video()=default;
std::vector<std::uint32_t> D3D11Video::submit(const DrawPacket& p){return impl_->submit(p);}
void D3D11Video::setRenderMode(RenderMode mode){if(impl_->mode!=mode){impl_->mode=mode;impl_->displayDirty=true;}}
bool D3D11Video::configureFrameQueue(unsigned maximumFrames){
    if(maximumFrames<1||maximumFrames>2)throw std::runtime_error("Invalid native presentation queue depth");
    ComPtr<IDXGIDevice1> queue;UINT actual=0;
    const bool applied=SUCCEEDED(impl_->hardware.device.As(&queue))&&SUCCEEDED(queue->SetMaximumFrameLatency(maximumFrames))&&SUCCEEDED(queue->GetMaximumFrameLatency(&actual))&&actual==maximumFrames;
    std::fprintf(stderr,"NAOMI_GPU_QUEUE requested_frames=%u maximum_frames=%u applied=%d\n",maximumFrames,actual,int(applied));return applied;
}
void D3D11Video::setIncrementalVideoUploads(bool enabled){if(impl_->incrementalVideo!=enabled){impl_->videoCache.invalidate();impl_->preparedUploads.invalidate();impl_->incrementalVideo=enabled;}}
alpha::gpu::UploadStats D3D11Video::lastVideoUpload()const{return impl_->lastUpload;}
VideoTimings D3D11Video::lastTimings()const{return impl_->timings;}
void D3D11Video::draw(const SDL_FRect& destination,unsigned flags){impl_->begin();if(impl_->displayDirty&&impl_->nativeWidth)impl_->display(false);if(impl_->width)impl_->presentation.draw(impl_->scene.read.Get(),impl_->width,impl_->height,impl_->revision,destination,flags);}
std::vector<std::uint32_t> D3D11Video::readNative(){impl_->begin();return impl_->pixels.readback(impl_->hardware.device.Get(),impl_->hardware.context.Get(),impl_->width*impl_->height);}
}
