#!/usr/bin/env bash
# Run from a source checkout with the owner's prepared menu directory.
set -euo pipefail
if [[ $# -ne 3 ]]; then
    echo "Usage: bash tests/check_v13_display.sh SDL3_PREFIX MENU_DIRECTORY NEW_OUTPUT_DIRECTORY" >&2
    exit 2
fi
root="$(cd "$(dirname "$0")/.." && pwd)"
sdk="$(cd "$1" && pwd)"
menu="$(cd "$2" && pwd)"
intro="$menu/SFAA-Intro.mp4"
kit="$root/third_party/RecompHostKit"
mkdir "$3"
out="$(cd "$3" && pwd)"
cd "$out"
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy
python3 -B "$root/tools/prepare_startup_intro.py" --source "$intro" --destination "$out/SFAA-Intro.mp4"
ffmpeg -v error -xerror -threads 3 -i "$intro" -map 0:v:0 -map 0:a:0 -f null -
flags=(-O0 -std=c++20 -I"$sdk/include" -I"$root/src" -I"$kit/include")
for src in "$kit"/src/{input,menu,overlay_sdl}.cpp "$root"/src/{startup_movie,presentation_options}.cpp; do
    "${CXX:-g++}" "${flags[@]}" -c "$src" -o "$(basename "$src").o"
done
for test in collection_shortcuts startup_sequence collection_startup display_prefs; do
    mkdir "$test.out"
    "${CXX:-g++}" "${flags[@]}" "$root/tests/$test.cpp" ./*.cpp.o \
        -L"$sdk/lib" -Wl,-rpath,"$sdk/lib" -lSDL3 -o "$test"
    if [[ "$test" == collection_shortcuts ]]; then
        ffmpeg -v error -xerror -threads 3 -filter_threads 1 -i "$intro" -an \
            -pix_fmt nv12 -threads 1 -f rawvideo pipe:1 | "./$test" "$menu" "$test.out"
    else
        "./$test" "$menu" "$test.out"
    fi
done
