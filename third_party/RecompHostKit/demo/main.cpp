#include "arena.hpp"
#include "recomp_hostkit/clock.hpp"
#include "recomp_hostkit/input.hpp"
#include "recomp_hostkit/overlay_sdl.hpp"
#include "recomp_hostkit/presentation.hpp"
#include "recomp_hostkit/session.hpp"
#include "recomp_hostkit/viewport.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

using namespace rhk;
using namespace rhk::net;
using namespace rhk::ui;
namespace {
Factory factory(){return []{return std::make_unique<demo::Arena>();};}
struct Window {SDL_Window* p=nullptr;~Window(){SDL_DestroyWindow(p);}};
struct Renderer {SDL_Renderer* p=nullptr;~Renderer(){SDL_DestroyRenderer(p);}};
struct Audio {SDL_AudioStream* p=nullptr;~Audio(){SDL_DestroyAudioStream(p);}};
struct Texture {SDL_Texture* p=nullptr;~Texture(){SDL_DestroyTexture(p);}};

// The demo is deliberately a complete small game. A recomp replaces Arena and
// its framebuffer producer, keeping the host/menu/session code independently.
class App {
 SDL_Window* window;SDL_Renderer* renderer;SDL_AudioStream* audio;
 Presentation presentation;SdlOverlay overlay;InputMapper input;Menu menu;
 Session session;Directory directory;Machine local{factory()(),1};
 std::filesystem::path prefs;Texture bezel;
 FilterFlags filters=filter_normal2x;bool original=false,bezel_enabled=true,muted=false,fullscreen=false,running=true;
 Config config{};std::string lobby_name="PLAYER LOBBY",server,endpoint="127.0.0.1:29870",invite;
 std::string capture_dir;int browser_page=0;int remap_player=0;bool remap_keyboard=false;
 bool last_match=false;u64 epoch=0,schedule=0;double last_time=0;u64 revision=0;
 std::vector<std::uint32_t> pixels;

 void message(std::string s){menu.notice(std::move(s));}
 void safe(const std::function<void()>& action){try{action();}catch(const std::exception& e){message(e.what());}}
 void save_settings(){
  std::ostringstream text;text<<"RHKDEMO1\n"<<filters<<' '<<original<<' '<<bezel_enabled<<' '<<muted<<' '<<unsigned(config.input_delay)<<' '<<unsigned(config.prediction)<<'\n'<<server<<'\n'<<lobby_name<<'\n';
  std::string error;if(!atomic_write(prefs/"settings.ini",text.str(),error))message(error);
 }
 Row action(std::string id,std::string label,std::function<void()> fn,std::string help={}){Row r;r.id=std::move(id);r.label=std::move(label);r.help=std::move(help);r.activate=[this,fn]{safe(fn);};return r;}
 Row toggle(std::string id,std::string label,std::function<bool()> get,std::function<void(bool)> set,std::string help={}){auto r=action(std::move(id),std::move(label),[=]{set(!get());},std::move(help));r.kind=Kind::Toggle;r.value=[get]{return get()?"ON":"OFF";};r.adjust=[set](int d){set(d>0);};return r;}
 Row text(std::string id,std::string label,std::string& storage,std::size_t limit,std::function<std::string(std::string_view)> validate={}){Row r;r.id=std::move(id);r.label=std::move(label);r.kind=Kind::Text;r.max_length=limit;r.value=[&storage]{return storage;};r.commit=[this,&storage,validate](std::string_view s){if(validate){auto error=validate(s);if(!error.empty())return error;}storage=s;save_settings();return std::string{};};return r;}
 void disconnect(){session.leave();last_match=false;schedule=0;epoch=SDL_GetTicksNS();if(audio)SDL_ClearAudioStream(audio);}
 void host(bool internet){
  disconnect();if(internet)session.host_relay(factory(),demo::identity(),server,lobby_name,config);else session.host(factory(),demo::identity(),config,29870,lobby_name);
  menu.navigate("room");
 }
 void join_direct(Role role){Endpoint address;if(!parse_endpoint(endpoint,address))throw std::invalid_argument("USE AN IPV4 ADDRESS:PORT");disconnect();session.join(factory(),demo::identity(),address,invite,role);menu.navigate("room");}
 void refresh(){directory.refresh(server,demo::identity());message("REFRESHING INTERNET LOBBIES");}
 void map(unsigned index){input.capture(remap_keyboard?Capture::Keyboard:Capture::Gamepad,unsigned(remap_player),index);message("RELEASE BUTTONS, THEN PRESS THE NEW INPUT; ESC CANCELS");}
 Page page(std::string_view id){
  Page p;
  if(id=="root"){
   p.title="MAIN MENU";p.root=true;p.description="ROLLBACK ARENA  /  P1 ARROWS  /  P2 W + S";
   p.rows={action("resume","RESUME",[this]{menu.close();}),action("options","OPTIONS",[this]{menu.navigate("options");}),action("online","ONLINE PLAY",[this]{menu.navigate("online");}),action("service","SERVICE",[this]{menu.navigate("service");}),action("quit","QUIT",[this]{running=false;})};
  }else if(id=="options"){
   p.title="OPTIONS";p.rows={action("video","VIDEO",[this]{menu.navigate("video");}),action("audio","AUDIO",[this]{menu.navigate("audio");}),action("controls","CONTROLS",[this]{menu.navigate("controls");})};
  }else if(id=="video"){
   p.title="VIDEO";p.description="FILTERS COMBINE; BEZEL AND OVERLAY ARE COMPOSITED LAST";
   for(auto pair:{std::pair{filter_normal2x,"NORMAL2X.FILT"},std::pair{filter_crt,"CRT"},std::pair{filter_sharp,"SHARP BILINEAR"},std::pair{filter_bilinear,"STANDARD BILINEAR"}}){const auto bit=pair.first;p.rows.push_back(toggle("f"+std::to_string(bit),pair.second,[this,bit]{return bool(filters&bit);},[this,bit](bool on){if(on)filters|=bit;else filters&=~bit;save_settings();}));}
   auto aspect=action("aspect","DISPLAY MODE",[this]{original=!original;save_settings();});aspect.kind=Kind::Choice;aspect.value=[this]{return original?"ORIGINAL 4:3":"NATIVE 16:9";};aspect.adjust=[this](int d){original=d<0;save_settings();};p.rows.push_back(aspect);
   p.rows.push_back(toggle("bezel","4:3 BEZEL ART",[this]{return bezel_enabled;},[this](bool on){bezel_enabled=on;save_settings();}));
   p.rows.push_back(toggle("fullscreen","FULLSCREEN",[this]{return fullscreen;},[this](bool on){if(SDL_SetWindowFullscreen(window,on))fullscreen=on;else message(SDL_GetError());}));
  }else if(id=="audio"){
   p.title="AUDIO";p.description="CONFIRMED FRAME AUDIO ONLY; ROLLBACK NEVER REPLAYS A SOUND";
   p.rows.push_back(toggle("mute","MUTE",[this]{return muted;},[this](bool on){muted=on;if(audio)SDL_ClearAudioStream(audio);save_settings();}));
  }else if(id=="controls"){
   p.title="CONTROLS";
   for(int player=0;player<2;++player)for(int keyboard=0;keyboard<2;++keyboard)p.rows.push_back(action("map"+std::to_string(player)+std::to_string(keyboard),"PLAYER "+std::to_string(player+1)+(keyboard?" KEYBOARD":" GAMEPAD"),[this,player,keyboard]{remap_player=player;remap_keyboard=bool(keyboard);menu.navigate("remap");}));
   p.rows.push_back(action("defaults","RESTORE DEFAULT BINDINGS",[this]{input.reset();std::string error;if(!input.save(prefs/"input.ini",error))message(error);else message("DEFAULT BINDINGS SAVED");}));
  }else if(id=="remap"){
   p.title="PLAYER "+std::to_string(remap_player+1)+(remap_keyboard?" KEYBOARD":" GAMEPAD");p.description=input.device_name(unsigned(remap_player));
   for(unsigned i=0;i<input.count();++i){auto r=action("action"+std::to_string(i),input.action(i).name,[this,i]{map(i);});r.value=[this,i]{return remap_keyboard?std::string(SDL_GetScancodeName(input.key(unsigned(remap_player),i))):input.label(input.binding(unsigned(remap_player),i));};p.rows.push_back(r);}
   if(!remap_keyboard){auto r=action("device","CONTROLLER",[this]{cycle_device(1);});r.kind=Kind::Choice;r.value=[this]{return input.device_name(unsigned(remap_player));};r.adjust=[this](int d){cycle_device(d);};p.rows.push_back(r);}
  }else if(id=="online"){
   p.title="ONLINE PLAY";p.description=session.info().status;
   if(session.info().busy())p.rows.push_back(action("room","CURRENT LOBBY",[this]{menu.navigate("room");}));
   p.rows.push_back(action("lan","LAN LOBBIES",[this]{session.discover(demo::identity());menu.navigate("lan");}));
   auto browse=action("internet","INTERNET LOBBIES",[this]{refresh();menu.navigate("internet");},"USES YOUR OWN HTTPS / WSS DIRECTORY AND RELAY");browse.enabled=[this]{return !server.empty();};p.rows.push_back(browse);
   p.rows.push_back(action("hostlan","HOST LAN LOBBY",[this]{host(false);}));
   auto host_net=action("hostnet","HOST INTERNET LOBBY",[this]{host(true);});host_net.enabled=[this]{return !server.empty();};p.rows.push_back(host_net);
   p.rows.push_back(action("direct","DIRECT CONNECTION",[this]{menu.navigate("direct");}));p.rows.push_back(action("settings","LOBBY SETTINGS",[this]{menu.navigate("netsettings");}));
  }else if(id=="netsettings"){
   p.title="LOBBY SETTINGS";p.description="DEPLOY THE INCLUDED SERVICE; SET ITS HTTPS ORIGIN HERE";
   p.rows.push_back(text("name","LOBBY NAME",lobby_name,24,[](std::string_view s){return valid_room_name(s)?std::string{}:"USE 1-24 ASCII CHARACTERS";}));
   p.rows.push_back(text("server","RELAY SERVER",server,200,[](std::string_view s){return s.empty()||(s.starts_with("https://")&&s.size()>8)?std::string{}:"USE AN HTTPS ORIGIN";}));
   for(int option=0;option<2;++option){auto r=action(option?"prediction":"delay",option?"PREDICTION LIMIT":"INPUT DELAY",[]{});r.kind=Kind::Choice;r.enabled=[this]{return !session.info().busy();};r.help="LOCKED WHILE CONNECTED; VALUES NEGOTIATED BEFORE THE MATCH";r.value=[this,option]{return std::to_string(option?config.prediction:config.input_delay)+" FRAMES";};r.adjust=[this,option](int d){if(option)config.prediction=u8(std::clamp(int(config.prediction)+d,2,12));else config.input_delay=u8(std::clamp(int(config.input_delay)+d,0,6));save_settings();};r.activate=[f=r.adjust]{f(1);};p.rows.push_back(r);}
  }else if(id=="direct"){
   p.title="DIRECT CONNECTION";p.description="PRIVATE INTERNET UDP REQUIRES A FORWARDED HOST PORT";
   p.rows.push_back(text("endpoint","HOST ADDRESS",endpoint,21));auto r=text("invite","INVITE CODE",invite,101);r.sensitive=true;p.rows.push_back(r);
   p.rows.push_back(action("play","JOIN AS PLAYER",[this]{join_direct(Role::Player);}));p.rows.push_back(action("watch","SPECTATE",[this]{join_direct(Role::Spectator);}));
  }else if(id=="lan"||id=="internet"){
   const bool internet=id=="internet";p.title=internet?"INTERNET LOBBIES":"LAN LOBBIES";p.cards=true;p.description=internet?(directory.busy()?"REFRESHING...":directory.error()):session.info().status;
   p.rows.push_back(action("refresh","REFRESH LOBBIES",[this,internet]{if(internet)refresh();else session.discover(demo::identity());}));
   if(internet){const auto rooms=directory.rooms();const int pages=std::max(1,int((rooms.size()+19)/20));browser_page=std::clamp(browser_page,0,pages-1);auto pager=action("pages","PAGE",[this,pages]{browser_page=(browser_page+1)%pages;});pager.kind=Kind::Choice;pager.value=[this,pages]{return std::to_string(browser_page+1)+" / "+std::to_string(pages);};pager.adjust=[this,pages](int d){browser_page=(browser_page+d+pages)%pages;};p.rows.push_back(pager);for(std::size_t n=std::size_t(browser_page)*20;n<std::min(rooms.size(),std::size_t(browser_page+1)*20);++n){const auto& room=rooms[n];
    auto add=[&](Role role){auto r=action(hex(room.id)+(role==Role::Player?"p":"s"),room.name+(role==Role::Player?" / JOIN":" / SPECTATE"),[this,room,role]{disconnect();session.join_relay(factory(),demo::identity(),server,room.id,role);menu.navigate("room");},std::to_string(room.players)+"/2 PLAYERS  |  "+std::to_string(room.spectators)+"/8 SPECTATORS"+(room.playing?"  |  IN MATCH":"  |  WAITING"));if(role==Role::Player)r.enabled=[room]{return !room.playing&&room.players<2;};else r.enabled=[room]{return room.spectators<8;};p.rows.push_back(r);};add(Role::Player);add(Role::Spectator);
   }}else{unsigned index=0;for(const auto& room:session.info().lobbies){const auto i=index++;for(const auto role:{Role::Player,Role::Spectator}){auto r=action("lan"+std::to_string(i)+(role==Role::Player?"p":"s"),room.name+(role==Role::Player?" / JOIN":" / SPECTATE"),[this,room,role]{const auto code=role==Role::Player?room.player_invitation:room.spectator_invitation;disconnect();session.join(factory(),demo::identity(),room.address,code,role);menu.navigate("room");},room.address.text()+"  |  "+std::to_string(room.spectators)+"/8 SPECTATORS");if(role==Role::Player)r.enabled=[room]{return !room.playing;};else r.enabled=[room]{return room.spectators<8;};p.rows.push_back(r);}}}
   if(p.rows.size()==(internet?2u:1u))p.rows.push_back({"empty","NO COMPATIBLE LOBBIES FOUND","",Kind::Label});
  }else if(id=="room"){
   const auto info=session.info();p.title=info.in_match()?"MATCH LOBBY":"LOBBY";p.description=info.status;
   if(info.in_match()){p.rows.push_back(action("resume","RESUME MATCH",[this]{menu.close();}));}
   auto start=action("start",info.in_match()?"RETURN TO LOBBY":"START MATCH",[this]{if(session.info().in_match())session.end_match();else session.start_match();});start.enabled=[this]{return session.info().host&&session.info().player_connected;};p.rows.push_back(start);
   auto count=action("count","CONNECTED",[]{});count.kind=Kind::Label;count.value=[info]{return std::to_string(1+unsigned(info.player_connected))+" PLAYERS / "+std::to_string(info.spectators)+" WATCHING";};p.rows.push_back(count);
   auto stats=action("frames","CONFIRMED / ROLLBACKS",[]{});stats.kind=Kind::Label;stats.value=[info]{return std::to_string(info.confirmed)+" / "+std::to_string(info.rollbacks);};p.rows.push_back(stats);
   for(const auto role:{Role::Player,Role::Spectator})p.rows.push_back(action(role==Role::Player?"copyplayer":"copywatch",role==Role::Player?"COPY PLAYER INVITE":"COPY SPECTATOR INVITE",[this,role]{const auto value=session.invitation(role);if(value.empty())message("INVITES ARE AVAILABLE TO A DIRECT HOST");else if(SDL_SetClipboardText(value.c_str()))message("INVITE COPIED; PASTE WITH CTRL+V ON THE OTHER PC");}));
   p.rows.push_back(action("leave","LEAVE LOBBY",[this]{disconnect();menu.back();}));
  }else if(id=="service"){
   p.title="SERVICE / DEBUG";p.description="GAME SERVICE CALLBACKS BELONG TO YOUR RECOMP ADAPTER";
   auto reset=action("reset","RESET LOCAL MATCH",[this]{local=Machine(factory()(),++revision+1);schedule=0;epoch=SDL_GetTicksNS();if(audio)SDL_ClearAudioStream(audio);menu.close();});reset.enabled=[this]{return !session.info().busy();};p.rows.push_back(reset);
   auto build=action("build","BUILD FINGERPRINT",[]{});build.kind=Kind::Label;build.value=[]{return hex(demo::identity()).substr(0,16);};p.rows.push_back(build);
   auto status=action("tick","DETERMINISTIC TICK",[]{});status.kind=Kind::Label;status.value=[]{return "60 / 1 HZ";};p.rows.push_back(status);
  }else throw std::invalid_argument("Unknown menu page");
  return p;
 }
 void cycle_device(int direction){const auto list=input.devices();if(list.empty()){message("NO GAMEPAD CONNECTED");return;}const auto current=input.device(unsigned(remap_player));const auto id=current?SDL_GetGamepadID(current):0;int i=-1;for(unsigned n=0;n<list.size();++n)if(list[n].id==id)i=int(n);i=(i+direction+int(list.size()))%int(list.size());input.select_device(unsigned(remap_player),list[unsigned(i)].id);}
 void queue(Output output){
  if(audio&&!muted&&!output.audio.empty()){
   if(SDL_GetAudioStreamQueued(audio)>48000*4/4)SDL_ClearAudioStream(audio);
   SDL_PutAudioStreamData(audio,output.audio.data(),int(output.audio.size()*sizeof(std::int16_t)));
  }
  if(session.info().role==Role::Spectator&&session.info().busy())return;
  for(const auto& effect:output.effects)if(effect.kind==1&&effect.a>=0&&effect.a<2){unsigned player=unsigned(effect.a);if(session.info().in_match())player=0;if(auto* pad=input.device(player))SDL_RumbleGamepad(pad,6000,10000,Uint32(effect.b));}
 }
 void framebuffer(const demo::ArenaState& state){
  const int h=original?480:360,offset=original?60:0;pixels.resize(std::size_t(640)*h);
  for(int y=0;y<h;++y)for(int x=0;x<640;++x){const bool grid=x%40==0||(y-offset)%40==0;const auto shade=unsigned(13+7*y/h);pixels[std::size_t(y)*640+x]=0xff000000u|((shade+unsigned(grid)*3)<<16)|((shade+8+unsigned(grid)*5)<<8)|(shade+18+unsigned(grid)*7);}
  auto rect=[&](int x,int y,int w,int height,std::uint32_t c){for(int row=std::max(0,y+offset);row<std::min(h,y+offset+height);++row)for(int col=std::max(0,x);col<std::min(640,x+w);++col)pixels[std::size_t(row)*640+col]=c;};
  rect(0,0,640,2,0xff536b87);rect(0,358,640,2,0xff536b87);for(int y=10;y<350;y+=18)rect(319,y,2,8,0xff33465d);
  auto number=[&](unsigned value,int x,std::uint32_t color){constexpr unsigned digits[]{63,6,91,79,102,109,125,7,127,111};const auto digit=[&](unsigned n,int xx){const unsigned mask=digits[n%10];const int parts[7][4]={{3,0,18,3},{21,3,3,18},{21,24,3,18},{3,42,18,3},{0,24,3,18},{0,3,3,18},{3,21,18,3}};for(unsigned i=0;i<7;++i)if(mask&(1u<<i))rect(xx+parts[i][0],20+parts[i][1],parts[i][2],parts[i][3],color);};digit(value/10,x);digit(value,x+32);};
  number(state.scores[0]%100,234,0xffe7785d);number(state.scores[1]%100,350,0xff87d7dc);
  rect(20,state.paddles[0]-30,10,60,0xffe7785d);rect(610,state.paddles[1]-30,10,60,0xff87d7dc);rect(state.x/65536-4,state.y/65536-4,8,8,state.serve?0xff9fafbe:0xfff0ede5);
  if(original){for(int y:{-52,404}){rect(12,y,616,1,0xff33465d);for(int x=16;x<624;x+=24)rect(x,y+12,8,4,0xff526578);}}
  presentation.upload(pixels,640,h);
 }
 void render(){
  const auto* machine=session.machine();const auto* game=dynamic_cast<const demo::Arena*>((machine?machine:&local)->game.get());framebuffer(game->state());
  int w=0,h=0;SDL_GetRenderOutputSize(renderer,&w,&h);SDL_SetRenderDrawColor(renderer,0,0,0,255);SDL_RenderClear(renderer);const auto v=fit_viewport(w,h,original?4:16,original?3:9);
  presentation.draw({0,0,640,float(original?480:360)},v,filters);if(original&&bezel_enabled)draw_bezel(renderer,bezel.p,v,w,h);
  if(session.info().in_match())overlay.spectators(session.info().spectators,v);overlay.draw(menu);
 }
 void make_bezel(){std::vector<std::uint32_t> art(1920*1080,0xff080b11);for(int y=0;y<1080;++y)for(int side:{0,1}){int center=side?1815:105;const int radius=50+int(12*std::sin(y*.014));for(int x=std::max(0,center-radius);x<std::min(1920,center+radius);++x){const auto edge=std::abs(x-center);art[std::size_t(y)*1920+x]=edge>radius-5?0xffe7785d:edge>radius-10?0xfff0ede5:0xff14222f;}}bezel.p=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STATIC,1920,1080);if(!bezel.p||!SDL_UpdateTexture(bezel.p,nullptr,art.data(),1920*4))throw std::runtime_error(SDL_GetError());}
 void capture(std::string name){SDL_RenderPresent(renderer);auto* surface=SDL_RenderReadPixels(renderer,nullptr);if(!surface)throw std::runtime_error(SDL_GetError());const auto path=std::filesystem::path(capture_dir)/(name+".bmp");const bool ok=SDL_SaveBMP(surface,path.string().c_str());SDL_DestroySurface(surface);if(!ok)throw std::runtime_error(SDL_GetError());}
public:
 App(SDL_Window* w,SDL_Renderer* r,SDL_AudioStream* a,std::string captures):window(w),renderer(r),audio(a),presentation(r),overlay(r),input({{"up","MOVE UP",{SDL_SCANCODE_UP,SDL_SCANCODE_W},{PadKind::Direction,0}},{"down","MOVE DOWN",{SDL_SCANCODE_DOWN,SDL_SCANCODE_S},{PadKind::Direction,1}}}),menu([this](std::string_view id){return page(id);}),capture_dir(std::move(captures)){
  char* path=SDL_GetPrefPath("RecompHostKit","RollbackArena");if(!path)throw std::runtime_error(SDL_GetError());prefs=path;SDL_free(path);std::string error;if(std::filesystem::exists(prefs/"input.ini")&&!input.load(prefs/"input.ini",error))message(error);
  std::ifstream file(prefs/"settings.ini",std::ios::binary);std::string saved(4097,'\0');file.read(saved.data(),std::streamsize(saved.size()));saved.resize(std::size_t(file.gcount()));if(saved.size()<=4096){std::istringstream in(saved);std::string magic;unsigned f=0,o=0,b=0,m=0,d=0,p=0;if(std::getline(in,magic)&&magic=="RHKDEMO1"&&in>>f>>o>>b>>m>>d>>p&&f<=filter_all&&o<=1&&b<=1&&m<=1&&d<=6&&p>=2&&p<=12){in.ignore(1,'\n');std::getline(in,server);std::getline(in,lobby_name);if(server.size()>200)server.clear();if(!valid_room_name(lobby_name))lobby_name="PLAYER LOBBY";filters=f;original=bool(o);bezel_enabled=bool(b);muted=bool(m);config={u8(d),u8(p)};}}
  make_bezel();epoch=SDL_GetTicksNS();last_time=epoch/1e9;
 }
 void screenshots(){
  std::filesystem::create_directories(capture_dir);for(unsigned i=0;i<145;++i)local.step((i%100<50)?1:2,(i%80<40)?2:1);
  menu.close(true);render();capture("Rollback_Arena");menu.open(true);render();capture("Home_Overlay");menu.navigate("options");menu.navigate("video");render();capture("Video_Options");menu.open(true);menu.navigate("online");render();capture("Online_Overlay");original=true;filters=filter_all;menu.close(true);render();capture("Original_Bezel_All_Filters");
 }
 void run(){while(running){
  const auto now=SDL_GetTicksNS();const auto seconds=now/1e9;const double dt=std::clamp(seconds-last_time,0.,.1);last_time=seconds;
  SDL_Event event;while(SDL_PollEvent(&event)){
   if(event.type==SDL_EVENT_QUIT){running=false;continue;}
   const auto result=input.event(event);if(result==InputEvent::Changed){std::string error;message(input.save(prefs/"input.ini",error)?"BINDING SAVED":error);}else if(result==InputEvent::Cancelled)message("REMAP CANCELLED");
   if(result==InputEvent::Capturing||result==InputEvent::Changed||result==InputEvent::Cancelled)continue;
   if(overlay.event(event,menu))continue;
  }
  overlay.update(dt,menu);session.poll(now/1000000);
  const bool match=session.info().in_match();if(match!=last_match){last_match=match;schedule=0;epoch=now;if(audio)SDL_ClearAudioStream(audio);if(match)menu.close();}
  if(!match&&menu.is_open())epoch=now-TickRate{}.time_ns(schedule);
  const auto target=deadline({},now,epoch,schedule).target;
  for(unsigned budget=0;schedule<target&&budget<8;++budget){
   if(match){if(session.info().role==Role::Spectator){session.catch_up();++schedule;}else if(session.tick(menu.is_open()?0:input.sample(0)))++schedule;else break;}
   else {if(menu.is_open())break;local.step(input.sample(0),input.sample(1));queue(std::move(local.output));++schedule;}
  }
  if(match){session.catch_up();queue({session.take_audio(),session.take_effects()});}
  render();SDL_RenderPresent(renderer);SDL_Delay(1);
 }}
};
}
int main(int argc,char** argv){
 try{
  std::string captures;for(int i=1;i<argc;++i){const std::string arg=argv[i];if(arg=="--capture-dir"&&i+1<argc)captures=argv[++i];else throw std::invalid_argument("Usage: RecompHostKitDemo [--capture-dir DIRECTORY]");}
  if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD|SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());
  {
   Window window;window.p=SDL_CreateWindow("Recomp HostKit / Rollback Arena / Home opens menu / P1 arrows, P2 W+S",1920,1080,SDL_WINDOW_RESIZABLE);if(!window.p)throw std::runtime_error(SDL_GetError());Renderer renderer;renderer.p=SDL_CreateRenderer(window.p,captures.empty()?nullptr:"software");if(!renderer.p)throw std::runtime_error(SDL_GetError());SDL_SetRenderVSync(renderer.p,1);
   Audio audio;SDL_AudioSpec format{};format.freq=48000;format.channels=2;format.format=SDL_AUDIO_S16;audio.p=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&format,nullptr,nullptr);if(audio.p)SDL_ResumeAudioStreamDevice(audio.p);
   App app(window.p,renderer.p,audio.p,captures);if(captures.empty())app.run();else app.screenshots();
  }
  SDL_Quit();return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Recomp HostKit",e.what(),nullptr);SDL_Quit();return 1;}
}
