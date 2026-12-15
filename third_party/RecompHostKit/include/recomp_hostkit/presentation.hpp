#pragma once
#include <SDL3/SDL.h>
#include "filters.hpp"
#include <span>
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include <stdexcept>

namespace rhk {
enum class Filter { Normal2x, CRT, SharpBilinear, Bilinear, Nearest };
inline constexpr const char* filter_names="Normal2x.filt\0CRT\0Sharp bilinear\0Standard bilinear\0Nearest\0";

// The filters operate on the rendered image only. Integer nearest prescaling
// followed by one linear sample produces sharp bilinear without changing
// sprite geometry, game ticks, or the original framebuffer.
class Presentation {
 SDL_Renderer* renderer;
 SDL_Texture *source=nullptr,*mask=nullptr;
 struct Pass{SDL_Texture* image=nullptr;int width=0,height=0;SDL_Texture* input=nullptr;std::uint64_t input_revision=0,revision=0;SDL_ScaleMode sampling=SDL_SCALEMODE_NEAREST;};
 struct Frame{SDL_Texture* image;int width,height;std::uint64_t revision;};
 std::array<Pass,3> passes{};
 int width=0,height=0,mask_width=0,mask_height=0;
 std::uint64_t revision=0,source_revision=0;
 Frame prescale(Frame frame,unsigned slot,int factor,SDL_ScaleMode sampling){
  factor=std::min({factor,8192/frame.width,8192/frame.height});while(factor>1&&std::uint64_t(frame.width)*frame.height*factor*factor>16777216u)--factor;if(factor<=1)return frame;auto& pass=passes[slot];int w=frame.width*factor,h=frame.height*factor;
  if(w!=pass.width||h!=pass.height){SDL_DestroyTexture(pass.image);pass.image=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_TARGET,w,h);if(!pass.image)throw std::runtime_error(SDL_GetError());pass.width=w;pass.height=h;pass.input_revision=0;SDL_SetTextureBlendMode(pass.image,SDL_BLENDMODE_NONE);}
  if(pass.input!=frame.image||pass.input_revision!=frame.revision||pass.sampling!=sampling){
   struct Restore{SDL_Renderer* r;SDL_Texture* target;SDL_Rect viewport{},clip{};float sx=1,sy=1;bool clipped=false,view=false;
    explicit Restore(SDL_Renderer* renderer):r(renderer),target(SDL_GetRenderTarget(r)){view=SDL_RenderViewportSet(r);SDL_GetRenderViewport(r,&viewport);clipped=SDL_RenderClipEnabled(r);SDL_GetRenderClipRect(r,&clip);SDL_GetRenderScale(r,&sx,&sy);}
    ~Restore(){SDL_SetRenderTarget(r,target);SDL_SetRenderScale(r,sx,sy);SDL_SetRenderViewport(r,view?&viewport:nullptr);SDL_SetRenderClipRect(r,clipped?&clip:nullptr);}
   } restore(renderer);
   if(!SDL_SetRenderTarget(renderer,pass.image))throw std::runtime_error(SDL_GetError());
   SDL_SetRenderScale(renderer,1,1);SDL_SetRenderViewport(renderer,nullptr);SDL_SetRenderClipRect(renderer,nullptr);
   SDL_SetTextureScaleMode(frame.image,sampling);if(!SDL_RenderTexture(renderer,frame.image,nullptr,nullptr))throw std::runtime_error(SDL_GetError());
   pass.input=frame.image;pass.input_revision=frame.revision;pass.sampling=sampling;pass.revision=++revision;
  }
  return {pass.image,w,h,pass.revision};
 }
public:
 explicit Presentation(SDL_Renderer* r):renderer(r){}
 ~Presentation(){release();}
 Presentation(const Presentation&)=delete;
 Presentation& operator=(const Presentation&)=delete;
 void release(){if(mask)SDL_DestroyTexture(mask);if(source)SDL_DestroyTexture(source);for(auto& pass:passes){SDL_DestroyTexture(pass.image);pass=Pass{};}mask=source=nullptr;width=height=mask_width=mask_height=0;source_revision=revision=0;}
 void upload(std::span<const std::uint32_t> pixels,int w,int h){
  if(w<=0||h<=0||w>8192||h>8192||std::uint64_t(w)*h>16777216u||pixels.size()!=std::size_t(w)*std::size_t(h))throw std::invalid_argument("Invalid source framebuffer");
  if(w!=width||h!=height){SDL_DestroyTexture(source);source=nullptr;width=w;height=h;
   source=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,w,h);
   if(!source)throw std::runtime_error(SDL_GetError());SDL_SetTextureBlendMode(source,SDL_BLENDMODE_NONE);
  }
  if(!SDL_UpdateTexture(source,nullptr,pixels.data(),w*4))throw std::runtime_error(SDL_GetError());source_revision=++revision;
 }
 void draw(SDL_FRect src,SDL_FRect dst,Filter filter){draw(src,dst,legacy_filter_flags(int(filter)));}
 void draw(SDL_FRect src,SDL_FRect dst,FilterFlags filters){
  if(!std::isfinite(src.x)||!std::isfinite(src.y)||!std::isfinite(src.w)||!std::isfinite(src.h)||!std::isfinite(dst.x)||!std::isfinite(dst.y)||!std::isfinite(dst.w)||!std::isfinite(dst.h)||src.w<=0||src.h<=0||dst.w<=0||dst.h<=0||std::abs(src.x)>16384||std::abs(src.y)>16384||src.w>16384||src.h>16384||std::abs(dst.x)>16384||std::abs(dst.y)>16384||dst.w>16384||dst.h>16384)throw std::invalid_argument("Invalid presentation rectangle");
  filters&=filter_all;
  if(!source)return;
  const SDL_FRect display_dst=dst;
  struct ClipRestore{SDL_Renderer* renderer;bool changed=false,enabled=false;SDL_Rect previous{};~ClipRestore(){if(changed)SDL_SetRenderClipRect(renderer,enabled?&previous:nullptr);}} clip{renderer};
  if(src.x!=0||src.y!=0||src.w!=width||src.h!=height){
   // Draw the complete canvas at one uniform pixel scale, clipping the
   // extra backing pixels at the viewport. A fractional texture crop is
   // rounded by some SDL backends and changes HUD sampling/alignment.
   clip.enabled=SDL_RenderClipEnabled(renderer);SDL_GetRenderClipRect(renderer,&clip.previous);
   SDL_Rect region{int(std::ceil(dst.x)),int(std::ceil(dst.y)),0,0};region.w=int(std::floor(dst.x+dst.w))-region.x;region.h=int(std::floor(dst.y+dst.h))-region.y;
   if(clip.enabled){int right=std::min(region.x+region.w,clip.previous.x+clip.previous.w),bottom=std::min(region.y+region.h,clip.previous.y+clip.previous.h);region.x=std::max(region.x,clip.previous.x);region.y=std::max(region.y,clip.previous.y);region.w=std::max(0,right-region.x);region.h=std::max(0,bottom-region.y);}
   if(!SDL_SetRenderClipRect(renderer,&region))throw std::runtime_error(SDL_GetError());clip.changed=true;
   float sx=dst.w/src.w,sy=dst.h/src.h;dst={dst.x-src.x*sx,dst.y-src.y*sy,width*sx,height*sy};src={0,0,float(width),float(height)};
  }
  Frame frame{source,width,height,source_revision};
  if(filters&filter_normal2x)frame=prescale(frame,0,2,SDL_SCALEMODE_NEAREST);
  // Standard bilinear is the final sampler by itself. In a combined stack it
  // adds a smooth 2x pass before sharp integer prescaling, so its switch remains
  // meaningful alongside Normal2x and sharp bilinear.
  if((filters&filter_bilinear)&&(filters&(filter_normal2x|filter_sharp)))frame=prescale(frame,1,2,SDL_SCALEMODE_LINEAR);
  if(filters&filter_sharp){int factor=std::clamp(int(std::floor(std::min(dst.w/frame.width,dst.h/frame.height))),1,8);frame=prescale(frame,2,factor,SDL_SCALEMODE_NEAREST);}
  float factor=float(frame.width)/width;src.x*=factor;src.y*=factor;src.w*=factor;src.h*=factor;
  bool one_to_one=std::abs(dst.w-src.w)<0.001f&&std::abs(dst.h-src.h)<0.001f;
  bool smooth=filters&(filter_sharp|filter_bilinear);
  SDL_SetTextureScaleMode(frame.image,(!smooth||one_to_one)?SDL_SCALEMODE_NEAREST:SDL_SCALEMODE_LINEAR);
  SDL_RenderTexture(renderer,frame.image,&src,&dst);
  if(filters&filter_crt){
   const int mw=std::clamp(int(std::lround(display_dst.w)),1,4096),mh=std::clamp(int(std::lround(display_dst.h)),1,2160);
   if(mw!=mask_width||mh!=mask_height){
    SDL_DestroyTexture(mask);mask=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STATIC,mw,mh);if(!mask)throw std::runtime_error(SDL_GetError());
    std::vector<std::uint32_t> pixels(std::size_t(mw)*mh);
    constexpr double pi=3.14159265358979323846;
    for(int y=0;y<mh;++y){double phase=(y+0.5)*height/mh;double scan=0.87-0.13*std::cos(2*pi*phase);double ny=2.0*(y+0.5)/mh-1;
     for(int x=0;x<mw;++x){double nx=2.0*(x+0.5)/mw-1;double vignette=1-0.12*(nx*nx+ny*ny);unsigned c[3];
      for(int k=0;k<3;++k)c[k]=unsigned(std::clamp(255.0*scan*vignette*((x%3==k)?1.0:0.94),0.0,255.0)+0.5);
      pixels[std::size_t(y)*mw+x]=0xff000000u|(c[0]<<16)|(c[1]<<8)|c[2];
     }
    }
    SDL_UpdateTexture(mask,nullptr,pixels.data(),mw*4);SDL_SetTextureBlendMode(mask,SDL_BLENDMODE_MOD);SDL_SetTextureScaleMode(mask,SDL_SCALEMODE_NEAREST);mask_width=mw;mask_height=mh;
   }
   SDL_RenderTexture(renderer,mask,nullptr,&display_dst);
  }
 }
};
}
