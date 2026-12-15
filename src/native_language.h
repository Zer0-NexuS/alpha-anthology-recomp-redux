#pragma once
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
namespace alpha {
enum class GameLanguage { Japanese, English };
inline GameLanguage parseGameLanguage(std::string_view value) {
    if(value=="english")return GameLanguage::English;
    if(value=="japanese")return GameLanguage::Japanese;
    throw std::runtime_error("Language must be english or japanese");
}
inline const char* languageArgument(GameLanguage language) {
    return language==GameLanguage::English?"english":"japanese";
}
inline const char* languageLabel(GameLanguage language) {
    return language==GameLanguage::English?"English":"Japanese";
}
inline GameLanguage savedGameLanguage(const std::filesystem::path& path) {
    std::ifstream file(path,std::ios::binary);
    if(!file)return GameLanguage::English;
    std::string value;std::getline(file,value);
    if(!value.empty()&&value.back()=='\r')value.pop_back();
    if(value.size()>16)throw std::runtime_error("Invalid saved language");
    return parseGameLanguage(value);
}
}
