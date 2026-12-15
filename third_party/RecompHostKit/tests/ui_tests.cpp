#ifdef NDEBUG
#undef NDEBUG
#endif
#include "recomp_hostkit/overlay_sdl.hpp"
#include "recomp_hostkit/input.hpp"
#include "recomp_hostkit/presentation.hpp"
#include "recomp_hostkit/viewport.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace rhk;using namespace rhk::ui;
struct VirtualPad{
 SDL_JoystickID id=0;SDL_Joystick* joystick=nullptr;
 VirtualPad(const char* name){SDL_VirtualJoystickDesc d{};SDL_INIT_INTERFACE(&d);d.type=SDL_JOYSTICK_TYPE_GAMEPAD;d.naxes=SDL_GAMEPAD_AXIS_COUNT;d.nbuttons=SDL_GAMEPAD_BUTTON_COUNT;d.button_mask=(1u<<SDL_GAMEPAD_BUTTON_COUNT)-1;d.axis_mask=(1u<<SDL_GAMEPAD_AXIS_COUNT)-1;d.name=name;id=SDL_AttachVirtualJoystick(&d);assert(id);joystick=SDL_OpenJoystick(id);assert(joystick);SDL_SetJoystickVirtualAxis(joystick,4,-32768);SDL_SetJoystickVirtualAxis(joystick,5,-32768);SDL_UpdateJoysticks();}
 void button(SDL_GamepadButton b,bool value){assert(SDL_SetJoystickVirtualButton(joystick,int(b),value));SDL_UpdateJoysticks();}
 void axis(SDL_GamepadAxis a,Sint16 value){assert(SDL_SetJoystickVirtualAxis(joystick,int(a),value));SDL_UpdateJoysticks();}
 ~VirtualPad(){SDL_CloseJoystick(joystick);SDL_DetachVirtualJoystick(id);}
};
int main(){
 SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");assert(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD));
 {
  VirtualPad one("HostKit P1"),two("HostKit P2");InputMapper input({{"up","UP",{SDL_SCANCODE_UP,SDL_SCANCODE_W},{PadKind::Direction,0}},{"down","DOWN",{SDL_SCANCODE_DOWN,SDL_SCANCODE_S},{PadKind::Direction,1}}});std::string error;
  assert(input.sample(0)==0&&input.sample(1)==0);one.axis(SDL_GAMEPAD_AXIS_LEFTY,-24000);assert(input.sample(0)==1);one.axis(SDL_GAMEPAD_AXIS_LEFTY,0);
  assert(input.assign_pad(0,0,{PadKind::Button,SDL_GAMEPAD_BUTTON_SOUTH},error));one.button(SDL_GAMEPAD_BUTTON_SOUTH,true);assert(input.sample(0)==1);one.button(SDL_GAMEPAD_BUTTON_SOUTH,false);
  assert(input.assign_pad(0,1,{PadKind::Button,SDL_GAMEPAD_BUTTON_SOUTH},error));one.button(SDL_GAMEPAD_BUTTON_SOUTH,true);assert(input.sample(0)==2);one.button(SDL_GAMEPAD_BUTTON_SOUTH,false);one.button(SDL_GAMEPAD_BUTTON_DPAD_DOWN,true);assert(input.sample(0)==1);one.button(SDL_GAMEPAD_BUTTON_DPAD_DOWN,false);
  assert(input.assign_pad(0,0,{PadKind::AxisPositive,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER},error));one.axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,32767);assert(input.sample(0)==1&&input.sample(1)==0);one.axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,-32768);
  input.reset();one.button(SDL_GAMEPAD_BUTTON_SOUTH,true);input.capture(Capture::Gamepad,0,0);SDL_Event e{};e.type=SDL_EVENT_GAMEPAD_BUTTON_DOWN;e.gbutton.which=one.id;e.gbutton.button=SDL_GAMEPAD_BUTTON_SOUTH;assert(input.event(e)==InputEvent::Capturing);one.button(SDL_GAMEPAD_BUTTON_SOUTH,false);e.type=SDL_EVENT_GAMEPAD_BUTTON_UP;assert(input.event(e)==InputEvent::Capturing);two.button(SDL_GAMEPAD_BUTTON_NORTH,true);e.type=SDL_EVENT_GAMEPAD_BUTTON_DOWN;e.gbutton.which=two.id;e.gbutton.button=SDL_GAMEPAD_BUTTON_NORTH;assert(input.event(e)==InputEvent::Capturing);two.button(SDL_GAMEPAD_BUTTON_NORTH,false);one.button(SDL_GAMEPAD_BUTTON_NORTH,true);e.gbutton.which=one.id;assert(input.event(e)==InputEvent::Changed&&input.sample(0)==1);one.button(SDL_GAMEPAD_BUTTON_NORTH,false);
  const auto path=std::filesystem::temp_directory_path()/"rhk-ui-tests"/"input.ini";assert(input.save(path,error));assert(input.assign_pad(0,0,{PadKind::Button,SDL_GAMEPAD_BUTTON_EAST},error));assert(input.load(path,error)&&input.binding(0,0)==(Binding{PadKind::Button,SDL_GAMEPAD_BUTTON_NORTH}));const auto before=input.binding(0,0);{std::ofstream f(path);f<<std::string(16385,'x');}assert(!input.load(path,error)&&input.binding(0,0)==before);assert(input.save(path,error));assert(input.save(path,error));assert(input.load(path,error));std::filesystem::remove_all(path.parent_path());
  input.capture(Capture::Keyboard,0,0);e={};e.type=SDL_EVENT_KEY_UP;e.key.scancode=SDL_SCANCODE_RETURN;input.event(e);e.type=SDL_EVENT_KEY_DOWN;e.key.scancode=SDL_SCANCODE_A;assert(input.event(e)==InputEvent::Changed&&input.key(0,0)==SDL_SCANCODE_A);
 }
 std::cout<<"PASS real SDL virtual controllers: remap, duplicate swap, stick/trigger, initiating-release capture, player isolation and bounded atomic persistence\n";
 bool toggle=false;std::string text;Menu* ptr=nullptr;Menu menu([&](std::string_view page){Page p;p.title=page=="root"?"MAIN MENU":"VIDEO";p.root=page=="root";if(p.root)p.rows.push_back({"options","OPTIONS","",Kind::Action,{},[&]{ptr->navigate("video");}});else {Row r;r.id="crt";r.label="CRT";r.kind=Kind::Toggle;r.value=[&]{return toggle?"ON":"OFF";};r.activate=[&]{toggle=!toggle;};r.adjust=[&](int d){toggle=d>0;};p.rows.push_back(r);Row t;t.id="text";t.label="NAME";t.kind=Kind::Text;t.max_length=8;t.value=[&]{return text;};t.commit=[&](std::string_view s){text=s;return std::string{};};p.rows.push_back(t);}return p;});ptr=&menu;menu.open(true);menu.key(Key::Accept);menu.key(Key::Accept);assert(toggle);menu.key(Key::Left);assert(!toggle);menu.key(Key::Down);menu.key(Key::Accept);menu.paste("Player\r\n");menu.key(Key::Accept);assert(text=="Player");menu.key(Key::Back);assert(menu.page()=="root");
 auto* surface=SDL_CreateSurface(1920,1080,SDL_PIXELFORMAT_ARGB8888);assert(surface);auto* renderer=SDL_CreateSoftwareRenderer(surface);assert(renderer);{
  SdlOverlay view(renderer);menu.navigate("video");view.draw(menu);SDL_RenderPresent(renderer);assert(SDL_SaveBMP(surface,"HostKit_UI_Test.bmp"));
 }
 SDL_DestroyRenderer(renderer);SDL_DestroySurface(surface);
 auto* small=SDL_CreateSurface(64,36,SDL_PIXELFORMAT_ARGB8888);assert(small);renderer=SDL_CreateSoftwareRenderer(small);assert(renderer);{
  Presentation image(renderer);std::vector<std::uint32_t> pixels(64);for(unsigned y=0;y<8;++y)for(unsigned x=0;x<8;++x)pixels[y*8+x]=(x+y)%2?0xff4080c0:0xffe08040;image.upload(pixels,8,8);auto* bezel=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STATIC,1,1);assert(bezel);const std::uint32_t red=0xffff0000;assert(SDL_UpdateTexture(bezel,nullptr,&red,4));const auto viewport=fit_viewport(64,36,4,3);
  for(unsigned flags=0;flags<16;++flags){SDL_SetRenderDrawColor(renderer,0,0,0,255);SDL_RenderClear(renderer);image.draw({0,0,8,8},viewport,flags);draw_bezel(renderer,bezel,viewport,64,36);SDL_RenderPresent(renderer);assert(reinterpret_cast<const std::uint32_t*>(small->pixels)[18*(small->pitch/4)]==red);assert(reinterpret_cast<const std::uint32_t*>(small->pixels)[18*(small->pitch/4)+32]!=red);}
  SDL_DestroyTexture(bezel);
 }
 SDL_DestroyRenderer(renderer);SDL_DestroySurface(small);SDL_Quit();std::cout<<"PASS reusable menu navigation/editing, font rendering,16 filter combinations and bezel composited above filters\n";
}
