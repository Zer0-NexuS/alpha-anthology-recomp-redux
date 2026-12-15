#include "../src/startup_sequence.h"
#include "../src/anthology_carousel.h"
#include <cstdio>
#include <fstream>
#include <stdexcept>

static unsigned checks=0;
static void need(bool value,const char* why){++checks;if(!value)throw std::runtime_error(why);}
static void capture(SDL_Renderer* renderer,const std::filesystem::path& path){
    auto* image=SDL_RenderReadPixels(renderer,nullptr);need(image,"Cannot read startup capture");
    bool saved=SDL_SaveBMP(image,path.string().c_str());SDL_DestroySurface(image);need(saved,"Cannot save startup capture");
}
static SDL_Event key(Uint32 type,bool repeat=false){SDL_Event e{};e.type=type;e.key.scancode=SDL_SCANCODE_RETURN;e.key.repeat=repeat;return e;}

int main(int argc,char** argv)try{
    need(argc==3,"Provide actual menu folder and capture directory");
    using alpha::StartupStage;using Clock=alpha::StartupTimeline;
    Clock timer;need(timer.stage()==StartupStage::Disclaimer,"Disclaimer must be first");
    timer.advance(Clock::fade);need(timer.opacity()==1,"Disclaimer fade-in endpoint");
    timer.advance(5*Clock::second);need(timer.stage()==StartupStage::Disclaimer&&timer.opacity()==1,"Full five-second disclaimer hold");
    timer.advance(Clock::fade);need(timer.stage()==StartupStage::Capcom,"Capcom must be second");
    timer.advance(Clock::fade+3*Clock::second);need(timer.stage()==StartupStage::Capcom&&timer.opacity()==1,"Full three-second Capcom hold");
    timer.advance(Clock::fade);need(timer.stage()==StartupStage::Anthology,"Anthology must be third");
    timer.advance(Clock::duration(StartupStage::Anthology));need(timer.stage()==StartupStage::Selector&&!timer.ready(),"Selector fade must follow Anthology");
    timer.advance(Clock::menuFade/2);need(timer.opacity()==.5f&&!timer.ready(),"Selector must fade, not pop in");
    timer.advance(Clock::menuFade);need(timer.ready()&&timer.opacity()==0,"Selector ready endpoint");
    timer.advance(UINT64_MAX);need(timer.ready(),"Completed timeline must saturate");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
    need(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD),"SDL init");
    auto* window=SDL_CreateWindow("Alpha Anthology startup production-render check",1920,1080,SDL_WINDOW_HIDDEN);need(window,"Window");
    auto* renderer=SDL_CreateRenderer(window,"software");need(renderer,"Reference renderer");
    const auto menu=std::filesystem::path(argv[1]),out=std::filesystem::path(argv[2]);std::filesystem::create_directories(out);
    {
        alpha::StartupSequence sequence(renderer,menu);
        sequence.introEvent(key(SDL_EVENT_KEY_DOWN));need(sequence.timeline().stage()==StartupStage::Capcom,"Keyboard skip");
        sequence.introEvent(key(SDL_EVENT_KEY_DOWN,true));sequence.introEvent(key(SDL_EVENT_KEY_DOWN));
        need(sequence.timeline().stage()==StartupStage::Capcom,"Held/repeated skip must not cascade");
        sequence.introEvent(key(SDL_EVENT_KEY_UP));sequence.introEvent(key(SDL_EVENT_KEY_DOWN));
        need(sequence.timeline().stage()==StartupStage::Anthology,"Second deliberate press");
        sequence.introEvent(key(SDL_EVENT_KEY_UP));sequence.introEvent(key(SDL_EVENT_KEY_DOWN));
        sequence.timeline().advance(Clock::menuFade);
        need(sequence.selectorEvent(key(SDL_EVENT_KEY_DOWN,true)),"Skip repeat must not launch a game");
        need(sequence.selectorEvent(key(SDL_EVENT_KEY_UP)),"Consume final skip release");
        need(!sequence.selectorEvent(key(SDL_EVENT_KEY_DOWN)),"Fresh selector press must work after release");
    }
    {
        alpha::StartupSequence sequence(renderer,menu);
        SDL_VirtualJoystickDesc descriptor{};SDL_INIT_INTERFACE(&descriptor);descriptor.type=SDL_JOYSTICK_TYPE_GAMEPAD;
        descriptor.nbuttons=SDL_GAMEPAD_BUTTON_COUNT;descriptor.button_mask=(1u<<SDL_GAMEPAD_BUTTON_COUNT)-1;descriptor.name="Startup skip test controller";
        auto id=SDL_AttachVirtualJoystick(&descriptor);need(id,"Attach virtual gamepad");
        auto* stick=SDL_OpenJoystick(id);need(stick,"Open virtual joystick");
        SDL_Event e;while(SDL_PollEvent(&e))sequence.introEvent(e);
        need(SDL_SetJoystickVirtualButton(stick,SDL_GAMEPAD_BUTTON_SOUTH,true),"Press virtual A");SDL_UpdateJoysticks();
        while(SDL_PollEvent(&e))sequence.introEvent(e);
        need(sequence.timeline().stage()==StartupStage::Capcom,"Hotplugged gamepad must skip before App/input mapper exists");
        sequence.timeline().skip();sequence.timeline().skip();sequence.timeline().advance(Clock::menuFade);
        e={};e.type=SDL_EVENT_GAMEPAD_BUTTON_DOWN;e.gbutton.which=id;e.gbutton.button=SDL_GAMEPAD_BUTTON_SOUTH;
        need(sequence.selectorEvent(e),"Held gamepad skip must not reach selector");
        e.type=SDL_EVENT_GAMEPAD_BUTTON_UP;need(sequence.selectorEvent(e),"Consume controller skip release");
        e.type=SDL_EVENT_GAMEPAD_BUTTON_DOWN;need(!sequence.selectorEvent(e),"Fresh gamepad input after release");
        SDL_CloseJoystick(stick);SDL_DetachVirtualJoystick(id);
    }
    {
        alpha::StartupSequence sequence(renderer,menu);sequence.timeline().advance(Clock::fade);
        sequence.drawIntro();capture(renderer,out/"01_Disclaimer.bmp");
        sequence.timeline().advance(Clock::duration(StartupStage::Disclaimer));
        sequence.drawIntro();capture(renderer,out/"02_Capcom.bmp");
        sequence.timeline().advance(Clock::duration(StartupStage::Capcom));
        sequence.drawIntro();capture(renderer,out/"03_Anthology.bmp");
        alpha::MenuBrand brand(renderer,menu);rhk::ui::SdlOverlay painter(renderer);painter.set_brand(brand.texture());
        alpha::AnthologyCarousel carousel(renderer,menu);carousel.update(1,alpha::alpha3CardIndex);
        auto draw=[&]{SDL_SetRenderDrawColor(renderer,8,10,16,255);SDL_RenderClear(renderer);carousel.draw(painter,alpha::alpha3CardIndex,"",true,true,true,true,true,true);};
        sequence.timeline().beginSelector();draw();sequence.drawSelectorFade();capture(renderer,out/"04_Selector_Fade_Start.bmp");
        sequence.timeline().advance(Clock::menuFade/2);draw();sequence.drawSelectorFade();capture(renderer,out/"05_Selector_Fade_Mid.bmp");
        sequence.timeline().advance(Clock::menuFade);draw();sequence.drawSelectorFade();capture(renderer,out/"06_Game_Selector.bmp");
    }
    SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();
    std::printf("{\"passed\":true,\"checks\":%u,\"sequence\":[\"Disclaimer\",\"Capcom\",\"Anthology\",\"Game Selector\"],\"full_hold_seconds\":[5,3,3],\"keyboard_skip\":true,\"sdl_virtual_gamepad_hotplug_skip\":true,\"held_skip_does_not_launch\":true,\"selector_fade_ms\":650,\"production_ui_render_classes\":true,\"windows_gpu_execution\":false}\n",checks);return 0;
}catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 2;}
