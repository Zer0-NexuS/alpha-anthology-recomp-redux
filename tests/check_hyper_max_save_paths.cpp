#include "Alpha_Anthology/src/hyper_max_save_paths.h"
#include <cassert>
#include <fstream>
#include <string>

int main(int argc, char **argv) {
    assert(argc == 2);
    const std::filesystem::path prefs = argv[1];
    const auto hyper = prefs / "hyper.state";
    const auto hyperMax = alpha::hyperMaxSaveDirectory(prefs);
    std::filesystem::create_directories(hyperMax);
    const auto disjoint = hyperMax / "game.state";
    assert(hyperMax == prefs / "saves" / "hyper-max");
    std::ofstream(hyper) << "HYPER";
    std::ofstream(disjoint) << "HYPER MAX";
    std::string stock, variant;
    std::getline(std::ifstream(hyper), stock);
    std::getline(std::ifstream(disjoint), variant);
    assert(stock == "HYPER" && variant == "HYPER MAX");
}
