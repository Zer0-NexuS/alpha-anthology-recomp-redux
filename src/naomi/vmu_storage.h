#pragma once
#include "vmu_files.h"
#include "../native_saves.h"
namespace alpha::naomi::vmu {
// Builds before language selection were Japanese. Retain their progress only
// in Japanese storage; every card is a private snapshot, never a shared path.
inline void migrate_japanese_storage(const fs::path& preferences,std::string_view platform,
                                     const char* platformSave) {
 auto target=alpha::languageSaveDirectory(preferences,platform,GameLanguage::Japanese);
 fs::create_directories(target);
 if(fs::is_regular_file(preferences/platformSave)&&!fs::exists(target/platformSave))
  fs::copy_file(preferences/platformSave,target/platformSave);
 for(unsigned p=1;p<=2;++p){auto name="vmu-player"+std::to_string(p)+".txt";
  if(fs::exists(target/name))continue;
  std::ifstream in(preferences/name,std::ios::binary|std::ios::ate);
  if(!in||in.tellg()<=0||in.tellg()>32768)continue;
  std::string value(std::size_t(in.tellg()),'\0');in.seekg(0);in.read(value.data(),value.size());if(!in)throw std::runtime_error("Cannot read previous VMU selection");
  auto source=fs::u8path(value);if(!fs::is_regular_file(source)||fs::file_size(source)!=imageSize)continue;
  auto card=target/"vmu"/("Legacy-Player"+std::to_string(p)+".bin");if(!fs::exists(card))write(card,read(source));
  auto text=fs::absolute(card).u8string();auto pending=target/(name+".pending");
  {std::ofstream out(pending,std::ios::binary);out.write(reinterpret_cast<const char*>(text.data()),text.size());out.flush();if(!out)throw std::runtime_error("Cannot retain Japanese VMU selection");}
  fs::rename(pending,target/name);
 }
}
}
