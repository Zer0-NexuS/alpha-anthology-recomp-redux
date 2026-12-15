#pragma once
#include "native_language.h"
namespace alpha {
inline std::string languageSaveWarning(GameLanguage language) {
    return std::string("You selected ")+languageLabel(language)+".\n\n"
        "English and Japanese use separate save files and VMUs.\n"
        "This launch will only load progress and VMU assignments for "+languageLabel(language)+".\n\n"
        "Switching languages uses separate progress. Return to game select to change the language.";
}
inline std::filesystem::path languageSaveDirectory(const std::filesystem::path& preferences,
                                                  std::string_view platform,GameLanguage language) {
    if(platform!="naomi"&&platform!="dreamcast")throw std::runtime_error("Unknown save platform");
    return preferences/"saves"/platform/languageArgument(language);
}
}
