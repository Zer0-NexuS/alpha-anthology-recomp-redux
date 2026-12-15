#pragma once
#include "recomp_hostkit/menu.hpp"
namespace alpha::naomi {
struct VmuMenuActions {
 std::function<std::string()> player,socket;
 std::function<void(int)> changePlayer;
 std::function<void()> insert,exportCard,eject;
};
inline rhk::ui::Page vmu_page(VmuMenuActions a){
 using namespace rhk::ui;Page p;p.title="DIGITAL VMU";p.description="DREAMCAST VMU / AUTOMATIC SAVING / SEGA VM MODE ENABLED";
 Row player;player.id="vmu-player";player.label="PLAYER";player.kind=Kind::Choice;player.value=std::move(a.player);player.adjust=a.changePlayer;player.activate=[fn=std::move(a.changePlayer)]{fn(1);};p.rows.push_back(std::move(player));
 Row socket;socket.id="vmu-status";socket.label="VMU SOCKET";socket.kind=Kind::Label;socket.value=std::move(a.socket);p.rows.push_back(std::move(socket));
 auto action=[&](const char* id,const char* label,const char* help,std::function<void()> fn){Row row;row.id=id;row.label=label;row.help=help;row.activate=std::move(fn);p.rows.push_back(std::move(row));};
 action("vmu-insert","INSERT VMU / IMPORT SAVE","CARD: BIN / VMU   SAVE: VMS / VMI / DCI   ORIGINAL FILES ARE KEPT",std::move(a.insert));
 action("vmu-export","EXPORT VMU IMAGE","EXPORT A COMPLETE CARD IMAGE TO USE WITH DREAMCAST",std::move(a.exportCard));
 action("vmu-eject","EJECT VMU","THE CARD IS REMOVED WHEN YOU RESUME",std::move(a.eject));return p;
}
}
