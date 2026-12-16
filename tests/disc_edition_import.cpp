#include "../src/disc_edition/media.h"

#include <algorithm>
#include <iostream>
#include <stdexcept>

int main(int argc, char** argv) try {
    using namespace alpha::discs;
    if (argc < 4 || argc > 5) throw std::runtime_error("usage: disc-edition-test <root> <media-key> <image|--scan> [--verify]");
    const auto profile = std::find_if(sources.begin(), sources.end(), [&](const auto& source) {
        return source.key == argv[2];
    });
    if (profile == sources.end()) throw std::runtime_error("Unknown media type.");
    const auto media = static_cast<Media>(profile - sources.begin());
    const auto root = fs::absolute(argv[1]);
    const bool scan = std::string_view(argv[3]) == "--scan";
    const auto mode = scan || (argc == 5 && std::string_view(argv[4]) == "--verify") ? ImportMode::Verify : ImportMode::Prepare;
    const auto progress = [](unsigned progress, std::string_view message) {
            if (progress % 10 == 0) std::cout << progress << "% " << message << '\n';
        };
    const auto result = scan ? scan_media(root, media, progress) : import_image(root, media, argv[3], progress, mode);
    const auto reopened = imported(root, media, mode);
    if (reopened.image != result.image || reopened.assets != result.assets || reopened.play_image != result.play_image)
        throw std::runtime_error("Saved import cannot reopen the same image and assets.");
    std::cout << "DISC_IMPORT_PASS " << profile->key << '\n';
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
