#include "native_options/original_display.h"
#include "native_options/original_display_video.h"
#include "gold_display_vectors163.h"
#include <sodium.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cstring>
#include <vector>

using namespace alpha::native_options;
namespace {
void need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
std::vector<uint8_t> read(const std::filesystem::path& path){
    std::ifstream stream(path,std::ios::binary);need(bool(stream),"Missing display reference");
    return {(std::istreambuf_iterator<char>(stream)),{}};
}
uint64_t number(const uint8_t* p,unsigned bytes){uint64_t out=0;for(unsigned i=0;i<bytes;++i)out|=uint64_t(p[i])<<(8*i);return out;}
void fingerprint(const std::vector<uint8_t>& bytes,const char* expected){
    std::array<uint8_t,32> sha{};crypto_hash_sha256(sha.data(),bytes.data(),bytes.size());char text[65];
    sodium_bin2hex(text,sizeof(text),sha.data(),sha.size());need(!std::strcmp(text,expected),"Display reference content identity differs");
}
}
int main(int argc,char**argv){try{
    need(argc==3,"Use source-root and evidence-directory");const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
    fingerprint(read(root/"cache/anthology/system/SLUS_213.17"),"45023320e27d6b1bfa2c1f4ebbb66aa93e5b9117650fe78d87667dbcfbf469be");
    fingerprint(read(root/"cache/anthology/modules/X_0526.dec"),"38946309c1a01b3ea0c63465c12e21fdec6a178dcd67e3a12e789f26b59c20c5");
    const auto vectors=read(root/"cache/tests/gold_display_vectors163.bin");fingerprint(vectors,goldDisplay163Sha256);
    need(vectors.size()==12+goldDisplay163Cases*78&&!std::memcmp(vectors.data(),"GLDDSP01",8)
         &&number(vectors.data()+8,4)==goldDisplay163Cases,"Invalid display reference layout");
    for(unsigned index=0;index<goldDisplay163Cases;++index){
        const auto* row=vectors.data()+12+index*78;const auto projection=originalDisplayProjection({row,6});
        for(unsigned r=0;r<7;++r)need(projection.registers[r]==number(row+6+r*8,8),"Compiled original display register differs from original reference");
        need(projection.sceneWidth==number(row+62,4)&&projection.sceneHeight==number(row+66,4)
             &&projection.sceneLeft==number(row+70,4)&&projection.sceneTop==number(row+74,4),"Compiled original ratio rounding differs");
    }
    need(SDL_Init(SDL_INIT_VIDEO),SDL_GetError());SDL_Window* window=nullptr;SDL_Renderer* renderer=nullptr;
    need(SDL_CreateWindowAndRenderer("Private original display diagnostic",640,448,SDL_WINDOW_HIDDEN,&window,&renderer),SDL_GetError());
    std::vector<uint8_t> pattern(640*448*4);
    for(unsigned y=0;y<448;++y)for(unsigned x=0;x<640;++x){const auto at=(y*640+x)*4;pattern[at]=(y%4<2)?255:0;pattern[at+1]=x%251;pattern[at+2]=(y%4<2)?0:255;pattern[at+3]=255;}
    SDL_Texture* texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,640,448);
    need(texture&&SDL_UpdateTexture(texture,nullptr,pattern.data(),640*4),SDL_GetError());need(SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_NONE),SDL_GetError());
    OriginalDisplayVideo video(renderer);
    auto render=[&](const std::array<uint8_t,6>& fields,const char* capture=nullptr){
        const auto projection=originalDisplayProjection(fields);
        need(SDL_SetRenderDrawColor(renderer,8,10,16,255)&&SDL_RenderClear(renderer),SDL_GetError());
        video.begin(640,448);
        need(SDL_SetTextureScaleMode(texture,projection.linear?SDL_SCALEMODE_LINEAR:SDL_SCALEMODE_NEAREST),SDL_GetError());
        const auto viewport=projection.scene({0,0,640,448});const SDL_FRect rectangle{float(viewport.x),float(viewport.y),float(viewport.width),float(viewport.height)};
        need(SDL_RenderTexture(renderer,texture,nullptr,&rectangle),SDL_GetError());video.present(projection);
        auto* raw=SDL_RenderReadPixels(renderer,nullptr);need(raw,SDL_GetError());auto* surface=SDL_ConvertSurface(raw,SDL_PIXELFORMAT_RGBA32);SDL_DestroySurface(raw);need(surface,SDL_GetError());
        if(capture)need(SDL_SaveBMP(surface,(out/capture).string().c_str()),SDL_GetError());
        std::vector<uint8_t> result(pattern.size());for(unsigned y=0;y<448;++y)std::memcpy(result.data()+y*640*4,static_cast<uint8_t*>(surface->pixels)+y*surface->pitch,640*4);
        SDL_DestroySurface(surface);return result;
    };
    const std::array<uint8_t,6> defaults{0,0,0,0,100,100};
    const auto baseline=render(defaults,"Display_Default.bmp");need(baseline==pattern,"Default native display changed original pixels");
    unsigned maximumError=0,negativeControls=0;
    for(unsigned sharpness=0;sharpness<=16;++sharpness){
        auto fields=defaults;fields[2]=sharpness;
        const auto picture=render(fields,sharpness==8?"Display_Sharpness8.bmp":sharpness==16?"Display_Sharpness16.bmp":nullptr);
        for(unsigned y=0;y<448;++y)for(unsigned x=0;x<640;++x)for(unsigned channel=0;channel<3;++channel){
            const auto at=(y*640+x)*4+channel;
            const int first=pattern[at],second=y+1<448?pattern[at+640*4]:0;
            const int expected=(first*(16-sharpness)+second*sharpness)/16;
            const unsigned error=unsigned(std::abs(int(picture[at])-expected));maximumError=std::max(maximumError,error);
            need(error<=2,"Native display sharpness pixels differ from original circuit blend");
        }
        if(sharpness){need(picture!=baseline,"Sharpness change is visually inert");++negativeControls;}
    }
    for(int horizontal=-16;horizontal<=16;++horizontal){
        auto fields=defaults;fields[0]=uint8_t(horizontal);fields[1]=uint8_t(16);
        const auto picture=render(fields,horizontal==16?"Display_Offset16.bmp":nullptr);
        const int dx=int(std::round(horizontal*.75)),dy=16;
        // SDL rounds native destination coordinates to its raster grid. Sample
        // only exact quarter-step offsets to keep this pixel oracle unambiguous.
        if(horizontal%4==0){
            for(int y=32;y<400;y+=13)for(int x=32;x<600;x+=17)
                for(unsigned channel=0;channel<3;++channel)
                    need(picture[((y+dy)*640+x+dx)*4+channel]==pattern[(y*640+x)*4+channel],"Native offset did not reach the output pixels");
        }
    }
    for(unsigned ratio=90;ratio<=100;++ratio){
        auto fields=defaults;fields[4]=fields[5]=ratio;
        const auto projection=originalDisplayProjection(fields);const auto picture=render(fields,ratio==90?"Display_Ratio90.bmp":nullptr);
        if(ratio<100){need(picture!=baseline,"Display ratio change is visually inert");++negativeControls;}
        const auto left=projection.sceneLeft,top=projection.sceneTop;
        if(left&&top)need(picture[0]==8&&picture[1]==10&&picture[2]==16,"Ratio calibration damaged its native margins");
        auto integer=projection;integer.integerPixels=true;
        const auto exact=integer.scene({192,204,1536,672});
        need(exact.x==192&&exact.y==204&&exact.width==1536&&exact.height==672,
             "Native ratio resampled the PC integer pixel grid");
    }
    // Negative control: the old unadapted presentation is the baseline. It
    // must fail every non-default sharpness/ratio comparison above.
    need(negativeControls==26,"Display negative control coverage differs");
    std::cout<<"GOLD_DISPLAY original_source_vectors="<<goldDisplay163Cases<<" full_register_match=true original_ratio_rounding=true default_pixels_exact=true sharpness_levels=17 maximum_blend_error="<<maximumError<<" actual_offset_pixels=true ratio_levels=11 old_unadapted_negative_controls="<<negativeControls<<" renderer=private_SDL\n";
    SDL_DestroyTexture(texture);return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
