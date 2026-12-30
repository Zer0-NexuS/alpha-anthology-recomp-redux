#pragma once
#include "bezel_art.h"
#ifdef _WIN32
#include <windows.h>

namespace alpha {
// Both retained disc players always present a 640x480 (4:3) view, or
// an integer multiple of it. The collection owns the two side panels.
// They never take focus, receive input or touch the game's swap chain.
class DiscBezel {
    HWND owner_{},panels_[2]{};
    RECT last_{};
    BezelSurface image_{nullptr,SDL_DestroySurface};
    Uint64 retry_=0;
    bool makePanel(int side,HWND owner,int x,int y,int w,int h){
        HWND& panel=panels_[side];
        if(!panel)panel=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_LAYERED|WS_EX_TRANSPARENT,
            L"STATIC",L"",WS_POPUP,0,0,0,0,owner,nullptr,GetModuleHandleW(nullptr),nullptr);
        if(!panel)return false;
        HDC dc=CreateCompatibleDC(nullptr);
        if(!dc)return false;
        BITMAPINFO format{};
        auto& f=format.bmiHeader;
        f.biSize=sizeof(f);f.biWidth=w;f.biHeight=-h;f.biPlanes=1;f.biBitCount=32;f.biCompression=BI_RGB;
        void* bits=nullptr;
        HBITMAP bitmap=CreateDIBSection(dc,&format,DIB_RGB_COLORS,&bits,nullptr,0);
        bool ok=false;
        if(bitmap&&bits){
            auto previous=SelectObject(dc,bitmap);
            SDL_Rect src{side?bezelImageWidth-bezelPanelWidth:0,0,bezelPanelWidth,bezelImageHeight};
            BezelSurface dest(SDL_CreateSurfaceFrom(w,h,SDL_PIXELFORMAT_BGRA32,bits,w*4),SDL_DestroySurface);
            if(dest && SDL_BlitSurfaceScaled(image_.get(),&src,dest.get(),nullptr,SDL_SCALEMODE_LINEAR)){
                POINT pos{x,y},from{};SIZE size{w,h};
                ok=UpdateLayeredWindow(panel,nullptr,&pos,&size,dc,&from,0,nullptr,ULW_OPAQUE)!=0;
            }
            SelectObject(dc,previous);
        }
        if(bitmap)DeleteObject(bitmap);
        DeleteDC(dc);
        if(ok)ShowWindow(panel,SW_SHOWNOACTIVATE);
        return ok;
    }
public:
    ~DiscBezel(){close();}
    void close(){
        for(auto& window:panels_){
            if(window && IsWindow(window) && GetWindowThreadProcessId(window,nullptr)==GetCurrentThreadId())DestroyWindow(window);
            window=nullptr;
        }
        owner_=nullptr;
        last_={};
    }
    void update(Uint32 pid){
        HWND window=GetForegroundWindow();DWORD foreground=0;
        if(window)GetWindowThreadProcessId(window,&foreground);
        RECT bounds{};POINT origin{};
        if(!pid||pid!=foreground||IsIconic(window)||GetWindow(window,GW_OWNER)||
           !GetClientRect(window,&bounds)||!ClientToScreen(window,&origin)){close();return;}
        const int w=bounds.right,h=bounds.bottom;
        OffsetRect(&bounds,origin.x,origin.y);
        if(owner_!=window)close();
        if(owner_&&EqualRect(&last_,&bounds)&&IsWindow(panels_[0])&&IsWindow(panels_[1]))return;
        const auto view=VideoViewport(w,h,640,480,DisplayMode::Authentic);
        const auto panels=BezelPanels(w,h,view);
        if(panels[0].w<1||panels[0].h<1){close();return;}
        if(SDL_GetTicks()<retry_)return;
        if(!image_){
            const auto art=LoadBezelSurface();
            if(art)image_.reset(SDL_ConvertSurface(art.get(),SDL_PIXELFORMAT_BGRA32));
            if(!image_){retry_=SDL_GetTicks()+2000;return;}
            SDL_SetSurfaceBlendMode(image_.get(),SDL_BLENDMODE_NONE);
        }
        // Round inward at both outer edges. Integer pixels can increase
        // the available side margins but can never shrink them here.
        const int width=int(panels[0].w),height=int(panels[0].h);
        const int margin=std::max(0,int((view.x-width)/2));
        for(int side=0;side<2;side++){
            if(!makePanel(side,window,origin.x+(side?w-width-margin:margin),origin.y+(h-height)/2,width,height)){
                close();retry_=SDL_GetTicks()+2000;return;
            }
        }
        owner_=window;last_=bounds;
    }
};
}
#endif
