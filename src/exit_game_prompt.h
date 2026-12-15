#pragma once

#include "../third_party/RecompHostKit/include/recomp_hostkit/menu.hpp"
#include <utility>

namespace alpha {
inline constexpr std::string_view exitGamePageId="confirm-game-exit";
inline constexpr std::string_view exitGameQuestion="Are you sure you want to exit?";

inline void requestGameExit(rhk::ui::Menu &menu){
    if(!menu.is_open())menu.open(true,std::string(exitGamePageId));
    else if(menu.page()!=exitGamePageId)menu.navigate(std::string(exitGamePageId));
}

inline rhk::ui::Page exitGamePage(rhk::ui::Menu &menu,std::function<void()> closeGame){
    rhk::ui::Page page;
    page.title=exitGameQuestion;
    rhk::ui::Row no,yes;
    no.id="no";no.label="No";no.activate=[&menu]{menu.back();};
    yes.id="yes";yes.label="Yes";yes.activate=std::move(closeGame);
    page.rows={std::move(no),std::move(yes)};
    return page;
}
}
