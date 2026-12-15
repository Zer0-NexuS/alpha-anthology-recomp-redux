// Production selector handoff/input classes, with a controlled short-lived
// child. This checks process/UI return, not native MAX gameplay or Windows GPU.
#include "../src/selector_return.h"
#include "../src/max_launcher.h"
#include "../src/anthology_carousel.h"
#include <fstream>
#include <iostream>
#include <thread>
static unsigned checks=0;
static void need(bool v,const char*s){++checks;if(!v)throw std::runtime_error(s);}
static SDL_Event enter(bool repeat=false){SDL_Event e{};e.type=SDL_EVENT_KEY_DOWN;e.key.scancode=SDL_SCANCODE_RETURN;e.key.repeat=repeat;return e;}
int main(int argc,char**argv)try{
 if(argc>1&&std::string_view(argv[1])=="--data"){std::this_thread::sleep_for(std::chrono::milliseconds(20));return 0;}
 need(argc==3,"menu folder and capture folder required");namespace fs=std::filesystem;fs::path out=argv[2];fs::create_directories(out);
 fs::copy_file(argv[0],fs::path(argv[0]).parent_path()/"AlphaMax",fs::copy_options::overwrite_existing);
 auto data=out/"controlled-child-files";fs::create_directories(data/"files/flash/font");std::ofstream(data/"image.bin").put(0);std::ofstream(data/"files/flash/font/jpn0.pgf").put(0);
 need(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD),"SDL init");auto*w=SDL_CreateWindow("Selector return regression",1920,1080,SDL_WINDOW_HIDDEN);need(w,"Window");auto*r=SDL_CreateRenderer(w,"software");need(r,"Renderer");
 {
  rhk::ui::SdlOverlay overlay(r);alpha::AnthologyCarousel carousel(r,argv[1]);alpha::MaxLauncher child;alpha::SelectorReturnInput gate;unsigned launches=0,index=0;
  for(unsigned i=0;i<alpha::collectionCards.size();++i)if(std::string_view(alpha::collectionCards[i].id)=="max")index=i;
  rhk::ui::Menu* menuPtr=nullptr;
  rhk::ui::Menu menu([&](std::string_view){rhk::ui::Page p;p.title="GAME SELECT";p.root=true;for(unsigned i=0;i<alpha::collectionCards.size();++i){rhk::ui::Row row;row.id=alpha::collectionCards[i].id;row.label=alpha::collectionCards[i].title;if(i==index)row.activate=[&]{++launches;child.launch(data);alpha::suspendSelectorForChild(*menuPtr,overlay);SDL_HideWindow(w);};p.rows.push_back(row);}return p;});menuPtr=&menu;
  auto event=[&](SDL_Event e){if(!gate.consume(e))overlay.event(e,menu);};
  auto returned=[&]{std::optional<int> code;auto deadline=SDL_GetTicks()+5000;while(!(code=child.poll())){need(SDL_GetTicks()<deadline,"Controlled child did not exit");SDL_Delay(1);}need(*code==0,"Clean child exit status");alpha::restoreSelectorFromChild(w,menu,overlay,index,gate);};
  menu.open(true);menu.select(index);SDL_Event held{};held.type=SDL_EVENT_GAMEPAD_BUTTON_DOWN;held.gbutton.button=SDL_GAMEPAD_BUTTON_DPAD_DOWN;overlay.event(held,menu);menu.select(index);
  event(enter());need(launches==1&&child.active()&&!menu.is_open(),"One launch suspends selector");returned();
  need(menu.is_open()&&menu.page()=="root"&&menu.selection()==int(index)&&!(SDL_GetWindowFlags(w)&SDL_WINDOW_HIDDEN),"Restored visible MAX card");
  overlay.update(.5,menu);need(menu.selection()==int(index),"Old held navigation was cleared");
  event(enter(true));event(enter());SDL_Event a{};a.type=SDL_EVENT_GAMEPAD_BUTTON_DOWN;a.gbutton.button=SDL_GAMEPAD_BUTTON_SOUTH;event(a);gate.afterPump(false);event(a);
  need(launches==1&&!child.active()&&gate.blocked(),"Exit/held/queued actions must not relaunch");
  gate.afterPump(true);event(enter(true));need(launches==1,"Delayed Enter auto-repeat cannot relaunch after neutral");
  need(alpha::maxExitNotice(0).empty(),"Clean exit is not an error");need(alpha::maxExitNotice(int(0xc000013au))=="MAX CLOSED","Console interrupt classification");need(alpha::maxExitNotice(70).find("ERROR 70")!=std::string::npos,"Native errors remain visible");
  SDL_SetRenderDrawColor(r,8,10,16,255);SDL_RenderClear(r);carousel.update(1,index);carousel.draw(overlay,menu.selection(),menu.notice(),true,true,true,true,true,true);auto* image=SDL_RenderReadPixels(r,nullptr);need(image,"Capture restored selector");need(SDL_SaveBMP(image,(out/"MAX_Returned_Selector.bmp").string().c_str()),"Save capture");SDL_DestroySurface(image);
  event(enter());need(launches==2&&child.active(),"A fresh intentional press can launch again");returned();gate.afterPump(true);need(launches==2&&!child.active(),"No automatic restart after second return");
 }
 SDL_DestroyRenderer(r);SDL_DestroyWindow(w);SDL_Quit();std::cout<<"{\"passed\":true,\"checks\":"<<checks<<",\"controlled_real_child_processes\":2,\"production_ui_and_handoff\":true,\"held_and_repeated_accept_blocked\":true,\"fresh_press_launches\":true,\"native_max_gameplay\":false,\"windows_execution\":false}\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 2;}
