#include "original_color_video.h"
#include "original_color_identity164.h"
#include "original_alpha2_color_identity176.h"
#include "original_zero2alpha_color_identity178.h"
#include "original_alpha_color_identity179.h"
#include "original_alpha3_color_identity181.h"
#include "original_upper_color_identity182.h"
#include "original_gemfighter_color_identity184.h"
#include <sodium.h>
#include <fstream>
#include <cstring>
#include <algorithm>

namespace alpha::native_options {
namespace {
void require(bool ok){if(!ok)throw std::runtime_error(SDL_GetError());}
unsigned little(const uint8_t* p,unsigned n){unsigned out=0;for(unsigned i=0;i<n;++i)out|=unsigned(p[i])<<(8*i);return out;}
std::vector<uint8_t> asset(const std::filesystem::path& root,const AssetIdentity& expected){
    std::ifstream f(root/expected.name,std::ios::binary|std::ios::ate);
    if(!f||f.tellg()!=expected.bytes)throw std::runtime_error("Missing original Color Edit masks");
    std::vector<uint8_t> bytes(expected.bytes);f.seekg(0);f.read(reinterpret_cast<char*>(bytes.data()),bytes.size());
    std::array<uint8_t,32> hash{};char text[65];crypto_hash_sha256(hash.data(),bytes.data(),bytes.size());sodium_bin2hex(text,sizeof(text),hash.data(),hash.size());
    if(!f||std::strcmp(text,expected.sha256))throw std::runtime_error("Original Color Edit mask identity differs");return bytes;
}
struct TargetRestore {SDL_Renderer* renderer;SDL_Texture* previous;~TargetRestore(){SDL_SetRenderTarget(renderer,previous);}};
}

OriginalColorVideo::OriginalColorVideo(SDL_Renderer* value,const std::filesystem::path& directory,OriginalMenuTitle title):renderer(value),
    tileLocations(title==OriginalMenuTitle::GemFighter?std::span<const ColorTileLocation>(originalGemFighterColorTiles):title==OriginalMenuTitle::Upper?std::span<const ColorTileLocation>(originalUpperColorTiles):title==OriginalMenuTitle::Alpha3?std::span<const ColorTileLocation>(originalAlpha3ColorTiles):title==OriginalMenuTitle::Alpha?std::span<const ColorTileLocation>(originalAlphaColorTiles):title==OriginalMenuTitle::Zero2Alpha?std::span<const ColorTileLocation>(originalZero2AlphaColorTiles):title==OriginalMenuTitle::Alpha2?std::span<const ColorTileLocation>(originalAlpha2ColorTiles):std::span<const ColorTileLocation>(originalColorTiles)){
    try{
        const auto assets=title==OriginalMenuTitle::GemFighter?std::span<const AssetIdentity>(originalGemFighterColorAssets):title==OriginalMenuTitle::Upper?std::span<const AssetIdentity>(originalUpperColorAssets):title==OriginalMenuTitle::Alpha3?std::span<const AssetIdentity>(originalAlpha3ColorAssets):title==OriginalMenuTitle::Alpha?std::span<const AssetIdentity>(originalAlphaColorAssets):title==OriginalMenuTitle::Zero2Alpha?std::span<const AssetIdentity>(originalZero2AlphaColorAssets):title==OriginalMenuTitle::Alpha2?std::span<const AssetIdentity>(originalAlpha2ColorAssets):std::span<const AssetIdentity>(originalColorAssets);
        for(const auto& expected:assets){
            const auto bytes=asset(directory,expected);const unsigned width=little(bytes.data()+8,4),height=little(bytes.data()+12,4);
            if(std::memcmp(bytes.data(),"AAMENU1\0",8)||bytes.size()!=16+size_t(width)*height*4)
                throw std::runtime_error("Original Color Edit mask layout differs");
            auto* texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,width,height);
            if(!texture)throw std::runtime_error(SDL_GetError());masks.push_back(texture);
            require(SDL_UpdateTexture(texture,nullptr,bytes.data()+16,width*4));
            require(SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_BLEND));require(SDL_SetTextureScaleMode(texture,SDL_SCALEMODE_NEAREST));
        }
        actor=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_TARGET,384,224);
        if(!actor)throw std::runtime_error(SDL_GetError());
        require(SDL_SetTextureBlendMode(actor,SDL_BLENDMODE_BLEND_PREMULTIPLIED));
    }catch(...){for(auto* texture:masks)SDL_DestroyTexture(texture);SDL_DestroyTexture(actor);throw;}
}
OriginalColorVideo::~OriginalColorVideo(){for(auto* texture:masks)SDL_DestroyTexture(texture);SDL_DestroyTexture(actor);}

void OriginalColorVideo::compose(const ColorPreviewData& preview){
    if(preview.palette.size()!=96||preview.objects.size()<36||preview.objects.size()>8192)
        throw std::runtime_error("Original Color Edit preview is incomplete");
    for(unsigned n=0;n<32;++n)if(preview.objects[n])throw std::runtime_error("Original Color Edit list header differs");
    const auto* end=preview.objects.data()+preview.objects.size()-4;
    if(little(end,4)!=0x80008000)throw std::runtime_error("Original Color Edit list terminator differs");
    TargetRestore restore{renderer,SDL_GetRenderTarget(renderer)};require(SDL_SetRenderTarget(renderer,actor));
    require(SDL_SetRenderDrawColor(renderer,0,0,0,0));require(SDL_RenderClear(renderer));
    // Compose original palette-index masks at the authored384x224grid. They
    // are predecoded assets; every composition operation below is a GPU draw.
    for(unsigned at=32;at+8<=preview.objects.size()-4;at+=8){
        const auto* data=preview.objects.data()+at;
        const unsigned x=little(data,2),y=little(data+2,2),code=little(data+4,2),attributes=little(data+6,2);
        const unsigned bank=y>>13&7,palette=attributes&31,nx=(attributes>>8&15)+1,ny=(attributes>>12&15)+1;
        if(palette>=3)throw std::runtime_error("Original Color Edit palette bank is unbound");
        const bool flipX=attributes&32,flipY=attributes&64;
        for(unsigned row=0;row<ny;++row)for(unsigned col=0;col<nx;++col){
            const unsigned cx=flipX?nx-1-col:col,cy=flipY?ny-1-row:row;
            const unsigned local=(flipX||flipY)?code+cx+16*cy:(code&~15u)+((code+cx)&15)+16*cy;
            const unsigned key=bank<<16|local;
            const auto found=std::lower_bound(tileLocations.begin(),tileLocations.end(),key,
                [](const auto& location,unsigned value){return location.key<value;});
            if(found==tileLocations.end()||found->key!=key)throw std::runtime_error("Original Color Edit tile is outside verified resources");
            auto* texture=masks.at(found->page);
            const int px=int((x+col*16)&1023)-64,py=int((y+row*16)&1023)-16;
            const SDL_FRect destination{float(px),float(py),16,16};
            const auto flip=SDL_FlipMode((flipX?SDL_FLIP_HORIZONTAL:0)|(flipY?SDL_FLIP_VERTICAL:0));
            for(unsigned pen=0;pen<15;++pen){
                const unsigned color=little(preview.palette.data()+palette*32+pen*2,2);
                const unsigned bright=15+(color>>12)*2;
                require(SDL_SetTextureColorMod(texture,(color>>8&15)*17*bright/45,(color>>4&15)*17*bright/45,(color&15)*17*bright/45));
                const SDL_FRect source{float(found->x),float(found->y+pen*16),16,16};
                require(SDL_RenderTextureRotated(renderer,texture,&source,&destination,0,nullptr,flip));
            }
        }
    }
    previousObjects.assign(preview.objects.begin(),preview.objects.end());previousPalette.assign(preview.palette.begin(),preview.palette.end());
}

void OriginalColorVideo::draw(const ColorPreviewData& preview,const SDL_FRect& destination,bool linear){
    if(!preview.active||preview.objects.empty())return;
    if(!std::equal(previousObjects.begin(),previousObjects.end(),preview.objects.begin(),preview.objects.end())
       ||!std::equal(previousPalette.begin(),previousPalette.end(),preview.palette.begin(),preview.palette.end()))compose(preview);
    require(SDL_SetTextureScaleMode(actor,linear?SDL_SCALEMODE_LINEAR:SDL_SCALEMODE_NEAREST));
    require(SDL_RenderTexture(renderer,actor,nullptr,&destination));
}
}
