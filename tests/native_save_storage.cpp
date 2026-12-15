#include "../src/naomi/vmu_storage.h"
#include <iostream>
int main(int argc,char**argv)try{
 if(argc!=2)return 2;namespace fs=std::filesystem;namespace v=alpha::naomi::vmu;
 auto root=fs::absolute(argv[1]);fs::create_directories(root);auto original=v::blank();v::write(root/"old-card.bin",original);
 {std::ofstream f(root/"vmu-player1.txt");f<<(root/"old-card.bin").string();}{std::ofstream f(root/"naomi-upper.save");f<<"previous Japanese progress";}
 auto en=alpha::languageSaveDirectory(root,"naomi",alpha::GameLanguage::English),jp=alpha::languageSaveDirectory(root,"naomi",alpha::GameLanguage::Japanese),dc=alpha::languageSaveDirectory(root,"dreamcast",alpha::GameLanguage::Japanese);
 if(alpha::languageSaveWarning(alpha::GameLanguage::English).find("You selected English.")==std::string::npos||alpha::languageSaveWarning(alpha::GameLanguage::Japanese).find("You selected Japanese.")==std::string::npos)throw std::runtime_error("Warning does not identify selected language");
 if(en==jp||jp==dc||en==dc)throw std::runtime_error("Save namespaces overlap");
 v::migrate_japanese_storage(root,"naomi","naomi-upper.save");
 if(!fs::exists(jp/"naomi-upper.save")||fs::exists(en/"naomi-upper.save")||fs::exists(en/"vmu-player1.txt"))throw std::runtime_error("Japanese progress copied into English");
 std::ifstream f(jp/"vmu-player1.txt");std::string name;std::getline(f,name);auto card=fs::u8path(name);if(card==root/"old-card.bin"||v::read(card)!=original)throw std::runtime_error("Legacy card was not isolated");
 auto changed=original;changed[0]^=1;v::write(card,changed);v::migrate_japanese_storage(root,"naomi","naomi-upper.save");
 if(v::read(card)!=changed||v::read(root/"old-card.bin")!=original)throw std::runtime_error("Migration overwrote progress or original card");
 fs::create_directories(en);{std::ofstream s(en/"naomi-upper.save");s<<"new English progress";}
 std::ifstream old(jp/"naomi-upper.save");std::string text;std::getline(old,text);if(text!="previous Japanese progress")throw std::runtime_error("English save modified Japanese progress");
 std::cout<<"Exclusive platform/language saves, VMU snapshots and non-destructive Japanese migration passed.\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
