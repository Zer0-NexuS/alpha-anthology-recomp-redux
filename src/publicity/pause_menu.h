#pragma once
#include "../build_version.h"
#include "../exit_game_prompt.h"
#include "../menu_brand.h"
#include "options_page.h"
#include "../../third_party/RecompHostKit/include/recomp_hostkit/input.hpp"
#include "../../third_party/RecompHostKit/include/recomp_hostkit/overlay_sdl.hpp"
#include <memory>
#include <algorithm>

namespace alpha::publicity {
// Host UI raster only. Gameplay tiles and pixels remain entirely on the GPU.
class PauseMenu {
    SDL_GPUDevice* device_;SDL_Surface* surface_=nullptr;SDL_Renderer* renderer_=nullptr;
    SDL_GPUTexture* texture_=nullptr;SDL_GPUTransferBuffer* upload_=nullptr;
    std::unique_ptr<MenuBrand> brand_;std::unique_ptr<rhk::ui::SdlOverlay> overlay_;
    PresentationOptions fallback_,*options_=&fallback_;rhk::ui::InputMapper* input_=nullptr;
    std::filesystem::path preferences_;std::function<void()> apply_;unsigned player_=0,action_=0;bool* fps_=nullptr;
    rhk::ui::Row action(std::string id,std::string text,std::function<void()> fn){
        rhk::ui::Row r;r.id=std::move(id);r.label=std::move(text);r.activate=[this,fn]{try{fn();}catch(const std::exception&e){menu.notice(e.what());}};return r;
    }
    void changed(){if(apply_)apply_();if(!preferences_.empty()){std::string error;if(!rhk::ui::atomic_write(preferences_/"publicity-settings.ini",options_->encode(),error))throw std::runtime_error(error);}}
    rhk::ui::Row choice(std::string id,std::string text,std::function<std::string()> value,std::function<void(int)> fn){
        auto adjust=[this,fn](int d){auto before=*options_;try{fn(d);changed();}catch(const std::exception&e){*options_=before;try{if(apply_)apply_();}catch(...){}menu.notice(e.what());}};
        auto r=action(std::move(id),std::move(text),[adjust]{adjust(1);});r.kind=rhk::ui::Kind::Choice;r.value=std::move(value);r.adjust=adjust;return r;
    }
    rhk::ui::Page page(std::string_view id){
        if(id=="publicity-filters")return display.page(menu,[this]{options_->original=true;options_->integerPixels=false;changed();},!options_->original);
        if(id==exitGamePageId)return exitGamePage(menu,[this]{exit=true;});
        rhk::ui::Page p;
        if(id=="root"||id=="pause"){
            p.title=ALPHA_COLLECTION_TITLE;p.description="CAPCOM POWER SYSTEM CHANGER";p.root=true;
            p.rows={action("resume","RESUME",[this]{menu.close(true);}),action("video","VIDEO OPTIONS",[this]{menu.navigate("video");}),action("audio","AUDIO OPTIONS",[this]{menu.navigate("audio");}),action("controls","CONTROLS",[this]{menu.navigate("controls");}),action("reset","RESTART GAME",[this]{reset=true;menu.close(true);}),action("exit","RETURN TO GAME SELECT",[this]{requestGameExit(menu);})};
        }else if(id=="video"){
            return optionsPage(true,*options_,[this]{changed();},[this](std::string text){menu.notice(std::move(text));},fps_,&display,&menu);
        }else if(id=="audio"){
            return optionsPage(false,*options_,[this]{changed();},[this](std::string text){menu.notice(std::move(text));});
        }else if(id=="controls"){
            p.title="CONTROLS";if(!input_){p.description="Controls: selector settings.";return p;}
            p.rows.push_back(choice("player","PLAYER",[this]{return std::to_string(player_+1);},[this](int){player_^=1;}));
            for(unsigned i=0;i<12;++i){auto row=action("bind"+std::to_string(i),input_->action(i).name,[this,i]{action_=i;menu.navigate("binding");});row.value=[this,i]{return std::string(SDL_GetScancodeName(input_->key(player_,i)))+" / "+input_->label(input_->binding(player_,i));};p.rows.push_back(std::move(row));}
            p.rows.push_back(action("defaults","RESTORE DEFAULT CONTROLS",[this]{input_->reset();std::string error;if(!input_->save(preferences_/"controllers.ini",error))throw std::runtime_error(error);}));
        }else if(id=="binding"){
            p.title="BIND CONTROL";p.rows={action("key","KEYBOARD",[this]{input_->capture(rhk::ui::Capture::Keyboard,player_,action_);menu.notice("PRESS A KEY / ESC TO CANCEL");}),action("pad","GAMEPAD",[this]{input_->capture(rhk::ui::Capture::Gamepad,player_,action_);menu.notice("PRESS A GAMEPAD CONTROL / ESC TO CANCEL");})};
        }else throw std::runtime_error("Unknown PUBLICITY menu page");return p;
    }
    static rhk::ui::Theme theme(){rhk::ui::Theme t;t.brand_title=ALPHA_COLLECTION_TITLE;t.root_width=860;return t;}
public:
    rhk::ui::Menu menu{[this](std::string_view id){return page(id);},theme()};bool reset=false,exit=false;
    PauseMenu(SDL_GPUDevice* device,const std::filesystem::path& folder):device_(device){
        surface_=SDL_CreateSurface(1920,1080,SDL_PIXELFORMAT_RGBA32);if(!surface_)throw std::runtime_error(SDL_GetError());
        renderer_=SDL_CreateSoftwareRenderer(surface_);if(!renderer_)throw std::runtime_error(SDL_GetError());
        brand_=std::make_unique<MenuBrand>(renderer_,folder);overlay_=std::make_unique<rhk::ui::SdlOverlay>(renderer_);overlay_->set_brand(brand_->texture());
        SDL_GPUTextureCreateInfo image{};image.type=SDL_GPU_TEXTURETYPE_2D;image.format=SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;image.usage=SDL_GPU_TEXTUREUSAGE_SAMPLER;image.width=1920;image.height=1080;image.layer_count_or_depth=1;image.num_levels=1;
        texture_=SDL_CreateGPUTexture(device_,&image);SDL_GPUTransferBufferCreateInfo transfer{};transfer.usage=SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;transfer.size=surface_->pitch*1080;upload_=SDL_CreateGPUTransferBuffer(device_,&transfer);
        if(!texture_||!upload_)throw std::runtime_error(SDL_GetError());
    }
    ~PauseMenu(){overlay_.reset();brand_.reset();SDL_DestroyRenderer(renderer_);SDL_DestroySurface(surface_);if(texture_)SDL_ReleaseGPUTexture(device_,texture_);if(upload_)SDL_ReleaseGPUTransferBuffer(device_,upload_);}
    DisplayPrefs display;
    void configure(PresentationOptions& options,rhk::ui::InputMapper* input,const std::filesystem::path& preferences,std::function<void()> apply,bool* fps=nullptr){options_=&options;input_=input;preferences_=preferences;display.load(preferences,"publicity",options.filter);apply_=std::move(apply);fps_=fps;}
    void event(const SDL_Event& e){overlay_->event(e,menu);}
    // Keep the optional CP Changer meter on the game surface, outside the caption.
    // Only the top 88x14 pixels of the existing menu buffer are transferred.
    void fpsBadge(SDL_GPUCommandBuffer* commands,SDL_GPUTexture* swap,Uint32 w,Uint32 h,double rate){
        if(w<100||h<28)return;
        SDL_SetRenderDrawColor(renderer_,8,10,16,255);
        SDL_FRect area{0,0,88,14};
        SDL_RenderFillRect(renderer_,&area);
        SDL_SetRenderDrawColor(renderer_,255,255,255,255);
        char label[16];SDL_snprintf(label,sizeof(label),"%5.1f FPS",rate);
        SDL_RenderDebugText(renderer_,4,3,label);SDL_RenderPresent(renderer_);
        auto* bytes=SDL_MapGPUTransferBuffer(device_,upload_,true);
        if(!bytes)throw std::runtime_error(SDL_GetError());
        for(int row=0;row<14;row++)std::memcpy(static_cast<unsigned char*>(bytes)+352*row,static_cast<unsigned char*>(surface_->pixels)+surface_->pitch*row,352);
        SDL_UnmapGPUTransferBuffer(device_,upload_);
        auto* copy=SDL_BeginGPUCopyPass(commands);
        SDL_GPUTextureTransferInfo from{};from.transfer_buffer=upload_;from.pixels_per_row=88;from.rows_per_layer=14;
        SDL_GPUTextureRegion to{};to.texture=texture_;to.w=88;to.h=14;to.d=1;
        SDL_UploadToGPUTexture(copy,&from,&to,true);SDL_EndGPUCopyPass(copy);
        Uint32 scale=w>1100?2:1;
        SDL_GPUBlitInfo b{};b.source.texture=texture_;b.source.w=88;b.source.h=14;
        b.destination.texture=swap;b.destination.x=w-88*scale-6;b.destination.y=6;
        b.destination.w=88*scale;b.destination.h=14*scale;b.load_op=SDL_GPU_LOADOP_LOAD;
        b.filter=SDL_GPU_FILTER_NEAREST;SDL_BlitGPUTexture(commands,&b);
    }
    SDL_GPUTexture* draw(SDL_GPUCommandBuffer* commands){
        overlay_->update(1./60,menu);SDL_SetRenderDrawColor(renderer_,8,10,16,255);SDL_RenderClear(renderer_);overlay_->draw(menu);SDL_RenderPresent(renderer_);
        auto* bytes=SDL_MapGPUTransferBuffer(device_,upload_,true);if(!bytes)throw std::runtime_error(SDL_GetError());std::memcpy(bytes,surface_->pixels,surface_->pitch*1080);SDL_UnmapGPUTransferBuffer(device_,upload_);
        auto* copy=SDL_BeginGPUCopyPass(commands);SDL_GPUTextureTransferInfo from{};from.transfer_buffer=upload_;from.pixels_per_row=surface_->pitch/4;from.rows_per_layer=1080;
        SDL_GPUTextureRegion to{};to.texture=texture_;to.w=1920;to.h=1080;to.d=1;SDL_UploadToGPUTexture(copy,&from,&to,true);SDL_EndGPUCopyPass(copy);return texture_;
    }
};
}
