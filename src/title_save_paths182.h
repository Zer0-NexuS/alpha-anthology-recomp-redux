#pragma once
#include <filesystem>
#include <string>
#include <string_view>
namespace alpha {
// The two Anthology Alpha3 variants never share a writable save directory.
inline bool isolatedSaveTitle(std::string_view key){return key=="alpha3"||key=="upper"||key=="sfz3mix";}
inline std::filesystem::path titleSaveDirectory(const std::filesystem::path& root,std::string_view key){return isolatedSaveTitle(key)?root/std::string(key):root;}
inline std::filesystem::path titleGameSavePath(const std::filesystem::path& root,std::string_view key,const char*suffix){return titleSaveDirectory(root,key)/(std::string(key)+suffix);}
inline std::filesystem::path titleNativeSavePath(const std::filesystem::path& root,std::string_view key){return titleSaveDirectory(root,key)/(isolatedSaveTitle(key)?"native-options.dat":"anthology-native-options.dat");}
inline std::filesystem::path titlePresentationSavePath(const std::filesystem::path& root,std::string_view key){return titleSaveDirectory(root,key)/"settings.ini";}
inline std::filesystem::path titleControllerSavePath(const std::filesystem::path& root,std::string_view key){return titleSaveDirectory(root,key)/"controllers.ini";}
}
