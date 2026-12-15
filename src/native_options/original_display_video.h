#pragma once
#include "original_display.h"
#include <SDL3/SDL.h>

namespace alpha::native_options {
class OriginalDisplayVideo {
    SDL_Renderer* renderer;
    SDL_Texture *frame=nullptr,*blend=nullptr,*previous=nullptr;
    int width=0,height=0;
    bool active=false;
    void ensure(SDL_Texture*&);
public:
    explicit OriginalDisplayVideo(SDL_Renderer* value):renderer(value){}
    ~OriginalDisplayVideo();
    void begin(int width,int height);
    void present(const OriginalDisplayProjection&);
    OriginalDisplayVideo(const OriginalDisplayVideo&)=delete;
    OriginalDisplayVideo& operator=(const OriginalDisplayVideo&)=delete;
};
}
