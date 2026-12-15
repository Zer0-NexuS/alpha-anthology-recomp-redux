#pragma once
#include "native_language.h"
#include "recomp_hostkit/menu.hpp"
namespace alpha {
inline rhk::ui::Page nativeLaunchPage(std::string title,std::function<GameLanguage()> language,
                                     std::function<void()> start,std::function<void()> change) {
 using namespace rhk::ui;Page page;page.title=std::move(title);
 Row play;play.id="start";play.label="START GAME";play.activate=std::move(start);page.rows.push_back(std::move(play));
 Row choice;choice.id="language";choice.label="LANGUAGE";choice.kind=Kind::Choice;
 choice.value=[language=std::move(language)]{return languageLabel(language());};
 choice.activate=change;choice.adjust=[change=std::move(change)](int){change();};page.rows.push_back(std::move(choice));
 return page;
}
}
