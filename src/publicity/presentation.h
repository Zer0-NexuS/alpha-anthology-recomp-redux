#pragma once
#include "../display_prefs.h"
#include "../bezel_art.h"
#include "../presentation_options.h"
#include "../video_viewport.h"
#include "shaders/precompiled.h"
#include <SDL3/SDL.h>
#include <array>
#include <stdexcept>

namespace alpha::publicity {
inline DisplayMode presentationMode(unsigned sourceWidth,const PresentationOptions& options){
    if(options.original&&options.integerPixels)return DisplayMode::IntegerPixels;
    // Layout follows the retained scanout, including a 384-dot cinematic
    // while the persistent preference still requests 16:9.
    return sourceWidth==384?DisplayMode::Authentic:DisplayMode::Wide;
}
// GPU-only final filtering, with the same filter enum and pixel rules as Saturn.
// The native indexed scene stays separate from this window-sized RGBA surface.
class Presentation {
    SDL_GPUDevice* device_;
    SDL_GPUGraphicsPipeline* pipeline_=nullptr;
    SDL_GPUSampler* sampler_=nullptr;
    SDL_GPUTexture* output_=nullptr;
    SDL_GPUTexture* bezel_=nullptr;
    Uint64 nextBezelAttempt_=0;
    unsigned width_=0,height_=0;
    bool drawBezel(SDL_GPUCommandBuffer* commands,Viewport view){
        const auto panels=BezelPanels(width_,height_,view);
        if(panels[0].w<1||panels[0].h<1)return false;
        if(!bezel_&&SDL_GetTicks()>=nextBezelAttempt_){
            nextBezelAttempt_=SDL_GetTicks()+2000;
            const auto image=LoadBezelSurface();
            if(!image)return false;
            BezelSurface surface(SDL_ConvertSurface(image.get(),SDL_PIXELFORMAT_RGBA32),SDL_DestroySurface);
            if(!surface)throw std::runtime_error(SDL_GetError());
            SDL_GPUTextureCreateInfo info{};
            info.type=SDL_GPU_TEXTURETYPE_2D;info.format=SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
            info.usage=SDL_GPU_TEXTUREUSAGE_SAMPLER;info.width=surface->w;info.height=surface->h;
            info.layer_count_or_depth=1;info.num_levels=1;
            bezel_=SDL_CreateGPUTexture(device_,&info);
            if(!bezel_)throw std::runtime_error(SDL_GetError());
            const auto bytes=Uint32(surface->pitch*surface->h);
            SDL_GPUTransferBufferCreateInfo transfer{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,bytes,0};
            auto* upload=SDL_CreateGPUTransferBuffer(device_,&transfer);
            if(!upload)throw std::runtime_error(SDL_GetError());
            auto* mapped=SDL_MapGPUTransferBuffer(device_,upload,false);
            if(!mapped){SDL_ReleaseGPUTransferBuffer(device_,upload);throw std::runtime_error(SDL_GetError());}
            SDL_memcpy(mapped,surface->pixels,bytes);
            SDL_UnmapGPUTransferBuffer(device_,upload);
            auto* copy=SDL_BeginGPUCopyPass(commands);
            SDL_GPUTextureTransferInfo from{upload,0,Uint32(surface->pitch/4),info.height};
            SDL_GPUTextureRegion to{};to.texture=bezel_;to.w=info.width;to.h=info.height;to.d=1;
            SDL_UploadToGPUTexture(copy,&from,&to,false);
            SDL_EndGPUCopyPass(copy);
            SDL_ReleaseGPUTransferBuffer(device_,upload);
        }
        if(!bezel_)return false;
        for(unsigned side=0;side<panels.size();++side){
            const auto& dst=panels[side];
            SDL_GPUBlitInfo blit{};
            blit.source={bezel_,0,0,side?bezelImageWidth-bezelPanelWidth:0u,0,bezelPanelWidth,bezelImageHeight};
            blit.destination={output_,0,0,Uint32(dst.x),Uint32(dst.y),Uint32(dst.w),Uint32(dst.h)};
            blit.load_op=side?SDL_GPU_LOADOP_LOAD:SDL_GPU_LOADOP_CLEAR;
            blit.clear_color={0,0,0,1};blit.filter=SDL_GPU_FILTER_LINEAR;
            SDL_BlitGPUTexture(commands,&blit);
        }
        return true;
    }
public:
    explicit Presentation(SDL_GPUDevice* device):device_(device){
        auto shader=[&](bool vertex){
            SDL_GPUShaderCreateInfo info{};info.code=vertex?shaders::vert:shaders::frag;
            info.code_size=vertex?sizeof(shaders::vert):sizeof(shaders::frag);
            info.format=SDL_GPU_SHADERFORMAT_SPIRV;info.entrypoint="main";
            info.stage=vertex?SDL_GPU_SHADERSTAGE_VERTEX:SDL_GPU_SHADERSTAGE_FRAGMENT;
            info.num_samplers=vertex?0:1;info.num_uniform_buffers=vertex?0:1;
            auto* result=SDL_CreateGPUShader(device_,&info);if(!result)throw std::runtime_error(SDL_GetError());return result;
        };
        auto* vertex=shader(true);auto* fragment=shader(false);
        SDL_GPUColorTargetDescription target{};target.format=SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        SDL_GPUGraphicsPipelineCreateInfo info{};info.vertex_shader=vertex;info.fragment_shader=fragment;
        info.primitive_type=SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        info.rasterizer_state.fill_mode=SDL_GPU_FILLMODE_FILL;info.rasterizer_state.cull_mode=SDL_GPU_CULLMODE_NONE;
        info.multisample_state.sample_count=SDL_GPU_SAMPLECOUNT_1;
        info.target_info.color_target_descriptions=&target;info.target_info.num_color_targets=1;
        pipeline_=SDL_CreateGPUGraphicsPipeline(device_,&info);
        SDL_ReleaseGPUShader(device_,vertex);SDL_ReleaseGPUShader(device_,fragment);
        SDL_GPUSamplerCreateInfo s{};s.min_filter=s.mag_filter=SDL_GPU_FILTER_LINEAR;
        s.mipmap_mode=SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
        s.address_mode_u=s.address_mode_v=s.address_mode_w=SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        sampler_=SDL_CreateGPUSampler(device_,&s);
        if(!pipeline_||!sampler_)throw std::runtime_error(SDL_GetError());
    }
    ~Presentation(){close();}
    void close(){if(output_)SDL_ReleaseGPUTexture(device_,output_);if(bezel_)SDL_ReleaseGPUTexture(device_,bezel_);if(sampler_)SDL_ReleaseGPUSampler(device_,sampler_);if(pipeline_)SDL_ReleaseGPUGraphicsPipeline(device_,pipeline_);output_=nullptr;bezel_=nullptr;sampler_=nullptr;pipeline_=nullptr;}
    SDL_GPUTexture* draw(SDL_GPUCommandBuffer* commands,SDL_GPUTexture* source,unsigned sourceWidth,unsigned sourceHeight,
                         unsigned outputWidth,unsigned outputHeight,const PresentationOptions& options,const DisplayPrefs* display=nullptr){
        if(!source||!sourceWidth||!sourceHeight||!outputWidth||!outputHeight)throw std::runtime_error("Invalid PUBLICITY presentation dimensions");
        if(width_!=outputWidth||height_!=outputHeight){
            if(output_)SDL_ReleaseGPUTexture(device_,output_);
            SDL_GPUTextureCreateInfo image{};image.type=SDL_GPU_TEXTURETYPE_2D;image.format=SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
            image.usage=SDL_GPU_TEXTUREUSAGE_COLOR_TARGET|SDL_GPU_TEXTUREUSAGE_SAMPLER;
            image.width=width_=outputWidth;image.height=height_=outputHeight;image.layer_count_or_depth=1;image.num_levels=1;
            output_=SDL_CreateGPUTexture(device_,&image);if(!output_)throw std::runtime_error(SDL_GetError());
        }
        const auto mode=presentationMode(sourceWidth,options);
        auto view=VideoViewport(outputWidth,outputHeight,sourceWidth,sourceHeight,mode);
        if(display)view=display->view(view,outputWidth,outputHeight,!options.original);
        const bool hasBezel=options.bezel&&options.original&&(!display||!display->fill)&&drawBezel(commands,view);
        SDL_GPUColorTargetInfo target{};target.texture=output_;target.load_op=hasBezel?SDL_GPU_LOADOP_LOAD:SDL_GPU_LOADOP_CLEAR;target.store_op=SDL_GPU_STOREOP_STORE;target.clear_color={0,0,0,1};
        auto* pass=SDL_BeginGPURenderPass(commands,&target,1,nullptr);if(!pass)throw std::runtime_error(SDL_GetError());
        SDL_GPUViewport viewport{float(view.x),float(view.y),float(view.width),float(view.height),0,1};SDL_SetGPUViewport(pass,&viewport);
        SDL_BindGPUGraphicsPipeline(pass,pipeline_);SDL_GPUTextureSamplerBinding binding{source,sampler_};SDL_BindGPUFragmentSamplers(pass,0,&binding,1);
        std::array<unsigned,8> constants{sourceWidth,sourceHeight,unsigned(std::lround(view.width)),unsigned(std::lround(view.height)),display?display->flags:DisplayPrefs::migrate(options.filter),options.scanlines,unsigned(std::clamp(std::floor(std::min(view.width/sourceWidth,view.height/sourceHeight)),1.,8.)),0};
        SDL_PushGPUFragmentUniformData(commands,0,constants.data(),sizeof(constants));SDL_DrawGPUPrimitives(pass,3,1,0,0);SDL_EndGPURenderPass(pass);return output_;
    }
};
}
