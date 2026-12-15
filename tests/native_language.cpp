#include "../src/native_language.h"
#include "../src/naomi/language.h"
#include <iostream>
int main(int argc,char**argv)try{
 if(argc!=2)return 2;const auto p=std::filesystem::path(argv[1]);std::filesystem::create_directories(p);
 auto check=[](bool ok){if(!ok)throw std::runtime_error("Language contract failure");};
 check(alpha::savedGameLanguage(p/"missing.ini")==alpha::GameLanguage::English);
 {std::ofstream f(p/"naomi-language.ini");f<<"japanese\r\n";}
 {std::ofstream f(p/"dreamcast-language.ini");f<<"english\n";}
 check(alpha::savedGameLanguage(p/"naomi-language.ini")==alpha::GameLanguage::Japanese);
 check(alpha::savedGameLanguage(p/"dreamcast-language.ini")==alpha::GameLanguage::English);
 bool rejected=false;try{alpha::parseGameLanguage("original");}catch(...){rejected=true;}check(rejected);
 check(alpha::naomi::platform_country()==0);
 {alpha::naomi::LanguageScope en(alpha::GameLanguage::English);check(alpha::naomi::platform_country()==1);{alpha::naomi::LanguageScope jp(alpha::GameLanguage::Japanese);check(alpha::naomi::platform_country()==0);}check(alpha::naomi::platform_country()==1);}
 check(alpha::naomi::platform_country()==0);
 std::cout<<"Language selection, independent persistence, strict parsing and adapter scope passed.\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
