/* Actual SDL/HostKit Normal2x render: final sampling must introduce no colors. */
#include "../src/presentation_options.h"
#include "../third_party/RecompHostKit/include/recomp_hostkit/presentation.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <unordered_set>

static unsigned checks;
#define CHECK(c) do{++checks;if(!(c)){fprintf(stderr,"Normal2x presentation check %u line %d: %s (%s)\n",checks,__LINE__,#c,SDL_GetError());exit(1);}}while(0)
static std::vector<uint32_t> pixels(SDL_Surface *surface){
    SDL_Surface *c=SDL_ConvertSurface(surface,SDL_PIXELFORMAT_ARGB8888);CHECK(c!=nullptr);std::vector<uint32_t> out(size_t(c->w)*c->h);
    for(int y=0;y<c->h;++y)std::copy_n(reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(c->pixels)+y*c->pitch),c->w,out.begin()+size_t(y)*c->w);
    SDL_DestroySurface(c);return out;
}
int main(int argc,char **argv){
    CHECK(argc==3);CHECK(SDL_Init(SDL_INIT_VIDEO));CHECK(alpha::PresentationOptions{}.filter==alpha::VideoFilter::Normal2x);
    SDL_Surface *canvas=SDL_CreateSurface(1920,1080,SDL_PIXELFORMAT_ARGB8888);CHECK(canvas);
    SDL_Renderer *renderer=SDL_CreateSoftwareRenderer(canvas);CHECK(renderer);
    {
        rhk::Presentation presentation(renderer);
        const std::vector<uint32_t> test{0xFF050A10,0xFFFC0000,0xFF00FC00,0xFF0000FC,0xFFFFF000,0xFFF000FF};
        presentation.upload(test,3,2);presentation.draw({0,0,3,2},{0,0,1920,1080},rhk::filter_normal2x);
        CHECK(SDL_FlushRenderer(renderer));
        auto readback=pixels(canvas);std::unordered_set<uint32_t> expected(test.begin(),test.end());
        CHECK(std::all_of(readback.begin(),readback.end(),[&](uint32_t c){return expected.contains(c);}));
        SDL_Surface *source=SDL_LoadBMP(argv[1]);CHECK(source);auto frame=pixels(source);
        presentation.upload(frame,source->w,source->h);
        SDL_SetRenderDrawColor(renderer,0,0,0,255);CHECK(SDL_RenderClear(renderer));
        presentation.draw({0,0,float(source->w),float(source->h)},{0,0,1920,1080},rhk::filter_normal2x);
        CHECK(SDL_FlushRenderer(renderer));
        expected=std::unordered_set<uint32_t>(frame.begin(),frame.end());readback=pixels(canvas);
        CHECK(std::all_of(readback.begin(),readback.end(),[&](uint32_t c){return expected.contains(c);}));
        CHECK(SDL_SaveBMP(canvas,argv[2]));SDL_DestroySurface(source);
    }
    SDL_DestroyRenderer(renderer);SDL_DestroySurface(canvas);SDL_Quit();
    printf("Normal2x: %u checks; synthetic and actual MAX 1080p output contains source colors only; nearest final sampler, no bilinear\n",checks);
}
