#include "original_display_video.h"
#include <stdexcept>

namespace alpha::native_options {
namespace {void require(bool ok){if(!ok)throw std::runtime_error(SDL_GetError());}}
OriginalDisplayVideo::~OriginalDisplayVideo(){
    if(active)SDL_SetRenderTarget(renderer,previous);
    SDL_DestroyTexture(frame);SDL_DestroyTexture(blend);
}
void OriginalDisplayVideo::ensure(SDL_Texture*& texture){
    if(texture)return;
    texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ABGR8888,SDL_TEXTUREACCESS_TARGET,width,height);
    if(!texture)throw std::runtime_error(SDL_GetError());
    require(SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_NONE));
    require(SDL_SetTextureScaleMode(texture,SDL_SCALEMODE_NEAREST));
}
void OriginalDisplayVideo::begin(int w,int h){
    if(active||w<=0||h<=0)throw std::runtime_error("Invalid original display target transition");
    if(width!=w||height!=h){SDL_DestroyTexture(frame);SDL_DestroyTexture(blend);frame=blend=nullptr;width=w;height=h;}
    ensure(frame);previous=SDL_GetRenderTarget(renderer);
    require(SDL_SetRenderTarget(renderer,frame));active=true;
    require(SDL_SetRenderDrawColor(renderer,8,10,16,255));require(SDL_RenderClear(renderer));
}
void OriginalDisplayVideo::present(const OriginalDisplayProjection& projection){
    if(!active)throw std::runtime_error("Original display target was not begun");
    SDL_Texture* output=frame;
    if(projection.firstCircuitAlpha!=128){
        ensure(blend);require(SDL_SetRenderTarget(renderer,blend));
        require(SDL_SetRenderDrawColor(renderer,0,0,0,255));require(SDL_RenderClear(renderer));
        require(SDL_SetTextureBlendMode(frame,SDL_BLENDMODE_BLEND));
        require(SDL_SetTextureAlphaModFloat(frame,float(projection.firstCircuitAlpha)/128));
        require(SDL_RenderTexture(renderer,frame,nullptr,nullptr));
        require(SDL_SetTextureBlendMode(frame,SDL_BLENDMODE_ADD));
        require(SDL_SetTextureAlphaModFloat(frame,1.f-float(projection.firstCircuitAlpha)/128));
        const SDL_FRect shifted{0,float(projection.secondCircuitY*height),float(width),float(height)};
        require(SDL_RenderTexture(renderer,frame,nullptr,&shifted));
        require(SDL_SetTextureAlphaModFloat(frame,1));require(SDL_SetTextureBlendMode(frame,SDL_BLENDMODE_NONE));
        output=blend;
    }
    require(SDL_SetRenderTarget(renderer,previous));active=false;
    const SDL_FRect destination{float(projection.offsetX*width),float(projection.offsetY*height),float(width),float(height)};
    require(SDL_RenderTexture(renderer,output,nullptr,&destination));
}
}
