#pragma once
#include "../third_party/RecompHostKit/include/recomp_hostkit/session.hpp"
#include "../third_party/RecompHostKit/include/recomp_hostkit/overlay_sdl.hpp"
#include "../third_party/RecompHostKit/include/recomp_hostkit/input.hpp"
#include <algorithm>
#include <optional>
#include <filesystem>
#include <fstream>
#include <sstream>
#include "online_service.h"

namespace alpha {
// Shared menu flow from the supplied HostKit, bound to a verified game factory.
class OnlineMenu {
    using Role=rhk::net::Role;
    using Row=rhk::ui::Row;using Page=rhk::ui::Page;using Kind=rhk::ui::Kind;
    rhk::net::Session session;
    rhk::net::Directory directory;
    rhk::net::Factory factory_;
    rhk::net::Key identity_{};
    rhk::ui::Menu* menu_=nullptr;
    std::filesystem::path preferences_;
    rhk::net::Config config{};
    std::string lobby_name="ALPHA ANTHOLOGY",server{onlineService},endpoint="127.0.0.1:29870",invite;
    int browser_page=0;
    void message(std::string s){if(menu_)menu_->notice(std::move(s));}
    void save_settings(){
        std::ostringstream out;out<<"AANET1\n"<<unsigned(config.input_delay)<<' '<<unsigned(config.prediction)<<'\n'<<server<<'\n'<<lobby_name<<'\n';
        std::string error;if(!rhk::ui::atomic_write(preferences_/"online.ini",out.str(),error))throw std::runtime_error(error);
    }
    Row action(std::string id,std::string label,std::function<void()> fn,std::string help={}){
        Row r;r.id=std::move(id);r.label=std::move(label);r.help=std::move(help);
        r.activate=[this,fn]{try{fn();}catch(const std::exception& e){message(e.what());}};return r;
    }
    Row text(std::string id,std::string label,std::string& storage,std::size_t limit,std::function<std::string(std::string_view)> validate={}){
        Row r;r.id=std::move(id);r.label=std::move(label);r.kind=Kind::Text;r.max_length=limit;r.value=[&storage]{return storage;};
        r.commit=[this,&storage,validate](std::string_view s){if(validate){auto error=validate(s);if(!error.empty())return error;}storage=s;save_settings();return std::string{};};return r;
    }
    void host(bool internet){disconnect();if(internet)session.host_relay(factory_,identity_,server,lobby_name,config);else session.host(factory_,identity_,config,29870,lobby_name);menu_->navigate("room");}
    void join_direct(Role role){rhk::net::Endpoint address;if(!rhk::net::parse_endpoint(endpoint,address))throw std::invalid_argument("USE AN IPV4 ADDRESS:PORT");disconnect();session.join(factory_,identity_,address,invite,role);menu_->navigate("room");}
    void refresh(){directory.refresh(server,identity_);message("REFRESHING INTERNET LOBBIES");}
public:
    explicit OnlineMenu(const std::filesystem::path& preferences):preferences_(preferences){
        std::ifstream f(preferences_/"online.ini",std::ios::binary|std::ios::ate);if(!f)return;
        if(f.tellg()<0||f.tellg()>1024)throw std::runtime_error("Invalid online settings size");f.seekg(0);
        std::string magic;unsigned d,p;if(!std::getline(f,magic)||magic!="AANET1"||!(f>>d>>p)||d>6||p<2||p>12)throw std::runtime_error("Invalid online settings");
        f.ignore(1,'\n');std::getline(f,server);std::getline(f,lobby_name);
        if(server.size()>200||(!server.empty()&&(!server.starts_with("https://")||server.size()<=8))||!rhk::net::valid_room_name(lobby_name))throw std::runtime_error("Invalid lobby preferences");config={std::uint8_t(d),std::uint8_t(p)};
    }
    void bind(rhk::net::Factory factory,const rhk::net::Key& identity){if(session.info().busy())return;factory_=std::move(factory);identity_=identity;}
    void disconnect(){session.leave();}
    rhk::net::Session& connection(){return session;}
    const rhk::net::Info& info()const{return session.info();}
    std::optional<Page> page(std::string_view id,rhk::ui::Menu& menu){
        using namespace rhk::net;menu_=&menu;Page p;
  if(id=="online"){
   p.title="ONLINE PLAY";p.description=session.info().status;
   if(session.info().busy())p.rows.push_back(action("room","CURRENT LOBBY",[this]{menu_->navigate("room");}));
   p.rows.push_back(action("lan","LAN LOBBIES",[this]{session.discover(identity_);menu_->navigate("lan");}));
   auto browse=action("internet","INTERNET LOBBIES",[this]{refresh();menu_->navigate("internet");},"FIND PLAYERS THROUGH A SECURE LOBBY SERVICE");browse.enabled=[this]{return !server.empty();};p.rows.push_back(browse);
   p.rows.push_back(action("hostlan","HOST LAN LOBBY",[this]{host(false);}));
   auto host_net=action("hostnet","HOST INTERNET LOBBY",[this]{host(true);});host_net.enabled=[this]{return !server.empty();};p.rows.push_back(host_net);
   p.rows.push_back(action("direct","DIRECT CONNECTION",[this]{menu_->navigate("direct");}));p.rows.push_back(action("settings","LOBBY SETTINGS",[this]{menu_->navigate("netsettings");}));
  }else if(id=="netsettings"){
   p.title="LOBBY SETTINGS";p.description="SET YOUR LOBBY NAME AND CONNECTION PREFERENCES";
   p.rows.push_back(text("name","LOBBY NAME",lobby_name,24,[](std::string_view s){return valid_room_name(s)?std::string{}:"USE 1-24 ASCII CHARACTERS";}));
   p.rows.push_back(text("server","RELAY SERVER",server,200,[](std::string_view s){return s.empty()||(s.starts_with("https://")&&s.size()>8)?std::string{}:"USE AN HTTPS ORIGIN";}));
   for(int option=0;option<2;++option){auto r=action(option?"prediction":"delay",option?"PREDICTION LIMIT":"INPUT DELAY",[]{});r.kind=Kind::Choice;r.enabled=[this]{return !session.info().busy();};r.help="LOCKED WHILE CONNECTED; VALUES NEGOTIATED BEFORE THE MATCH";r.value=[this,option]{return std::to_string(option?config.prediction:config.input_delay)+" FRAMES";};r.adjust=[this,option](int d){if(option)config.prediction=u8(std::clamp(int(config.prediction)+d,2,12));else config.input_delay=u8(std::clamp(int(config.input_delay)+d,0,6));save_settings();};r.activate=[f=r.adjust]{f(1);};p.rows.push_back(r);}
  }else if(id=="direct"){
   p.title="DIRECT CONNECTION";p.description="PRIVATE INTERNET UDP REQUIRES A FORWARDED HOST PORT";
   p.rows.push_back(text("endpoint","HOST ADDRESS",endpoint,21));auto r=text("invite","INVITE CODE",invite,101);r.sensitive=true;p.rows.push_back(r);
   p.rows.push_back(action("play","JOIN AS PLAYER",[this]{join_direct(Role::Player);}));p.rows.push_back(action("watch","SPECTATE",[this]{join_direct(Role::Spectator);}));
  }else if(id=="lan"||id=="internet"){
   const bool internet=id=="internet";p.title=internet?"INTERNET LOBBIES":"LAN LOBBIES";p.cards=true;p.description=internet?(directory.busy()?"REFRESHING...":directory.error()):session.info().status;
   p.rows.push_back(action("refresh","REFRESH LOBBIES",[this,internet]{if(internet)refresh();else session.discover(identity_);}));
   if(internet){const auto rooms=directory.rooms();const int pages=std::max(1,int((rooms.size()+19)/20));browser_page=std::clamp(browser_page,0,pages-1);auto pager=action("pages","PAGE",[this,pages]{browser_page=(browser_page+1)%pages;});pager.kind=Kind::Choice;pager.value=[this,pages]{return std::to_string(browser_page+1)+" / "+std::to_string(pages);};pager.adjust=[this,pages](int d){browser_page=(browser_page+d+pages)%pages;};p.rows.push_back(pager);for(std::size_t n=std::size_t(browser_page)*20;n<std::min(rooms.size(),std::size_t(browser_page+1)*20);++n){const auto& room=rooms[n];
    auto add=[&](Role role){auto r=action(hex(room.id)+(role==Role::Player?"p":"s"),room.name+(role==Role::Player?" / JOIN":" / SPECTATE"),[this,room,role]{disconnect();session.join_relay(factory_,identity_,server,room.id,role);menu_->navigate("room");},std::to_string(room.players)+"/2 PLAYERS  |  "+std::to_string(room.spectators)+"/8 SPECTATORS"+(room.playing?"  |  IN MATCH":"  |  WAITING"));if(role==Role::Player)r.enabled=[room]{return !room.playing&&room.players<2;};else r.enabled=[room]{return room.spectators<8;};p.rows.push_back(r);};add(Role::Player);add(Role::Spectator);
   }}else{unsigned index=0;for(const auto& room:session.info().lobbies){const auto i=index++;for(const auto role:{Role::Player,Role::Spectator}){auto r=action("lan"+std::to_string(i)+(role==Role::Player?"p":"s"),room.name+(role==Role::Player?" / JOIN":" / SPECTATE"),[this,room,role]{const auto code=role==Role::Player?room.player_invitation:room.spectator_invitation;disconnect();session.join(factory_,identity_,room.address,code,role);menu_->navigate("room");},room.address.text()+"  |  "+std::to_string(room.spectators)+"/8 SPECTATORS");if(role==Role::Player)r.enabled=[room]{return !room.playing;};else r.enabled=[room]{return room.spectators<8;};p.rows.push_back(r);}}}
   if(p.rows.size()==(internet?2u:1u))p.rows.push_back({"empty","NO COMPATIBLE LOBBIES FOUND","",Kind::Label});
  }else if(id=="room"){
   const auto info=session.info();p.title=info.in_match()?"MATCH LOBBY":"LOBBY";p.description=info.status;
   if(info.in_match()){p.rows.push_back(action("resume","RESUME MATCH",[this]{menu_->close();}));}
   auto start=action("start",info.in_match()?"RETURN TO LOBBY":"START MATCH",[this]{if(session.info().in_match())session.end_match();else session.start_match();});start.enabled=[this]{return session.info().host&&session.info().player_connected;};p.rows.push_back(start);
   auto count=action("count","CONNECTED",[]{});count.kind=Kind::Label;count.value=[info]{return std::to_string(1+unsigned(info.player_connected))+" PLAYERS / "+std::to_string(info.spectators)+" WATCHING";};p.rows.push_back(count);
   auto stats=action("frames","CONFIRMED / ROLLBACKS",[]{});stats.kind=Kind::Label;stats.value=[info]{return std::to_string(info.confirmed)+" / "+std::to_string(info.rollbacks);};p.rows.push_back(stats);
   for(const auto role:{Role::Player,Role::Spectator})p.rows.push_back(action(role==Role::Player?"copyplayer":"copywatch",role==Role::Player?"COPY PLAYER INVITE":"COPY SPECTATOR INVITE",[this,role]{const auto value=session.invitation(role);if(value.empty())message("INVITES ARE AVAILABLE TO A DIRECT HOST");else if(SDL_SetClipboardText(value.c_str()))message("INVITE COPIED; PASTE WITH CTRL+V ON THE OTHER PC");}));
   p.rows.push_back(action("leave","LEAVE LOBBY",[this]{disconnect();menu_->back();}));
  }else return std::nullopt;
  return p;
    }
};
}
