#include "../src/disc_edition/media.h"

#include <algorithm>
#include <iostream>
#include <stdexcept>

int main(int argc, char** argv) try {
    using namespace alpha::discs;
    if (argc != 4) throw std::runtime_error("usage: disc-edition-test <root> <media-key> <image>");
    const auto profile = std::find_if(sources.begin(), sources.end(), [&](const auto& source) {
        return source.key == argv[2];
    });
    if (profile == sources.end()) throw std::runtime_error("Unknown media type.");
    const auto media = static_cast<Media>(profile - sources.begin());
    const auto root = fs::absolute(argv[1]);
    const auto result = import_image(root, media, argv[3],
        [](unsigned progress, std::string_view message) {
            if (progress % 10 == 0) std::cout << progress << "% " << message << '\n';
        });
    const auto reopened = imported(root, media);
    if (reopened.image != result.image || reopened.assets != result.assets)
        throw std::runtime_error("Saved import cannot reopen the same image and assets.");
    std::cout << "DISC_IMPORT_PASS " << profile->key << '\n';
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
