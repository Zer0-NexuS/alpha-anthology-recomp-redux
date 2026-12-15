#pragma once
#include <cstdint>
#include <filesystem>
#include <vector>
namespace alpha {
std::vector<uint8_t> ReadHyperAudio(const std::filesystem::path &path,size_t limit);
}
