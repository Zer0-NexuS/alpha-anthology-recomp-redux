#pragma once
#include "../native_language.h"
namespace alpha::naomi {
using Language=alpha::GameLanguage;
inline thread_local Language active_language=Language::Japanese;
class LanguageScope {
 Language previous_;
public:
 explicit LanguageScope(Language value):previous_(active_language){active_language=value;}
 ~LanguageScope(){active_language=previous_;}
 LanguageScope(const LanguageScope&)=delete;
 LanguageScope& operator=(const LanguageScope&)=delete;
};
inline unsigned platform_country(){return active_language==Language::English?1u:0u;}
}
