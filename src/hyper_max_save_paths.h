#pragma once
#include <filesystem>

namespace alpha {

inline std::filesystem::path hyperMaxSaveDirectory(const std::filesystem::path &preferences) {
    return preferences / "saves" / "hyper-max";
}

}
