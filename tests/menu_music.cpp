#include "menu_music.h"
#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
std::vector<int16_t> pcm;
float gain = -1;
unsigned closedStreams = 0;

void require(bool condition, const char *message) {
    if (!condition) throw std::runtime_error(message);
}
}

// Capture the samples entering SDL without relying on audio device timing.
extern "C" bool __wrap_SDL_PutAudioStreamData(SDL_AudioStream *, const void *data, int bytes) {
    const auto *samples = static_cast<const int16_t *>(data);
    pcm.insert(pcm.end(), samples, samples + bytes / sizeof(*samples));
    return true;
}

extern "C" bool __real_SDL_SetAudioStreamGain(SDL_AudioStream *, float);
extern "C" bool __wrap_SDL_SetAudioStreamGain(SDL_AudioStream *stream, float value) {
    gain = value;
    return __real_SDL_SetAudioStreamGain(stream, value);
}

extern "C" void __real_SDL_DestroyAudioStream(SDL_AudioStream *);
extern "C" void __wrap_SDL_DestroyAudioStream(SDL_AudioStream *stream) {
    if (stream) ++closedStreams;
    __real_SDL_DestroyAudioStream(stream);
}

int main(int argc, char **argv) try {
    if (argc != 2 && argc != 3) return 2;
    require(SDL_Init(SDL_INIT_AUDIO), SDL_GetError());
    if (argc == 3) {
        alpha::MenuMusic silent(argv[2]);
        silent.update(true, 70);
        silent.update(false, 0);
        silent.update(true, 70);
        require(pcm.empty() && closedStreams == 0, "An absent optional MP3 opened a carousel audio stream");
    }
    alpha::MenuMusic music(argv[1]);
    music.update(true, 70);
    const auto beginning = pcm;
    require(!beginning.empty() && gain == 0.7f &&
            std::any_of(beginning.begin(), beginning.end(), [](int16_t sample) { return sample != 0; }),
            "The carousel did not play the supplied MP3");
    pcm.clear();
    music.update(true, 25);
    require(gain == 0.25f && !pcm.empty() && pcm != beginning && closedStreams == 0,
            "Changing the volume interrupted playback");
    pcm.clear();
    music.update(false, 0);
    require(closedStreams == 1 && pcm.empty(), "Starting a game left the carousel stream open");
    music.update(true, 25);
    require(pcm == beginning && gain == 0.25f, "Returning to the carousel did not restart the track");
    music.update(false, 0);
    require(closedStreams == 2, "The restarted carousel stream did not close");
    SDL_Quit();
    std::cout << "Menu music replay passed\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
