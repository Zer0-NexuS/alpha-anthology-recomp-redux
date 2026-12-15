// Private diagnostic for the ordered native CP Changer scanout. It records
// actual composed pixels and scene IDs from a cold start without RAM edits.
#include "../src/publicity/game_data.h"
#include "../src/publicity/widescreen.h"
#include <array>
#include <cstdio>

using Scene = std::array<unsigned, 4>;
static Scene readScene(cps2recomp::Machine& machine) {
    return {machine.Read16(0xff8000), machine.Read16(0xff8004),
            machine.Read16(0xff8008), machine.Read16(0xff800c)};
}

int main(int argc, char** argv) try {
    if (argc != 7) return 2;
    const bool japan = std::string_view(argv[3]) == "japan";
    const std::string_view mode = argv[4];
    const bool play = std::string_view(argv[5]) == "play";
    const unsigned fields = std::stoul(argv[6]);
    const std::filesystem::path output = argv[2];
    std::filesystem::create_directories(output);
    const auto cartridge = alpha::publicity::load(argv[1], japan);
    cps2recomp::Machine machine(cartridge);
    machine.cpuMode = cps2recomp::M68K::Mode::Native;
    machine.soundMode = cps2recomp::Z80::Mode::Native;
    machine.ownPicture = false;
    machine.Reset();
    machine.nativeVideo.recording = true;
    alpha::publicity::Widescreen widescreen;
    std::ofstream trace(output/"Frames.csv");
    trace << "frame,main,step,part,sub,after_main,after_step,width,left_black,right_black,lit_pixels,hash,stage\n";
    Scene last{};
    for (unsigned field=0; field<fields; ++field) {
        machine.players[0] = machine.players[1] = 0;
        if (play) {
            if (field>=2100 && field<2110) machine.players[0]=1<<10;
            if ((field>=2300 && field<2310) || (field>=2500 && field<2510)) machine.players[0]=1<<4;
            if (field>=2800 && field%60<10) machine.players[0]=(1<<4)|(1<<7);
        }
        const auto scene = readScene(machine);
        const bool enabled = mode == "wide" || (mode == "switch" && (field/60)%2 == 0);
        widescreen.beforeFrame(machine, enabled);
        machine.RunFrame();
        machine.audio.clear();
        if (field%12 && scene==last && mode!="switch") continue;
        last = scene;
        cps2recomp::NativeVideo::FrameData frame;
        if (!machine.nativeVideo.LastFrame(frame)) continue;
        const unsigned width = 384 + 2 * frame.options.side;
        std::vector<uint32_t> pixels(width*224);
        cps2recomp::NativeVideo::DrawFrame(frame, pixels.data(), width);
        auto empty = [&](unsigned x) {
            for (unsigned y=8; y<216; ++y) if (pixels[y*width+x]&0xffffffu) return false;
            return true;
        };
        unsigned left=0,right=0,lit=0;
        while (left<width && empty(left)) ++left;
        while (right<width && empty(width-1-right)) ++right;
        uint64_t hash = 14695981039346656037ull;
        for (const auto pixel : pixels) {
            lit += (pixel&0xffffffu) != 0;
            hash = (hash ^ (pixel&0xffffffu))*1099511628211ull;
        }
        const auto after = readScene(machine);
        trace<<field+1<<','<<scene[0]<<','<<scene[1]<<','<<scene[2]<<','<<scene[3]<<','
             <<after[0]<<','<<after[1]<<','<<width<<','<<left<<','<<right<<','<<lit<<','<<hash<<','
             <<machine.Read16(0xffae00)/2<<'\n';
        // Keep periodic pictures for visual review without recording every field.
        if (lit>8000 && (field%120==0 || (left>=16 && left<=96 && field%60==0))) {
            std::ofstream image(output/(std::to_string(field+1)+".ppm"),std::ios::binary);
            image<<"P6\n"<<width<<" 224\n255\n";
            for (const auto pixel : pixels) {
                const char rgb[]{char(pixel),char(pixel>>8),char(pixel>>16)};
                image.write(rgb,3);
            }
            if (!image) throw std::runtime_error("CP Changer audit capture failed");
        }
    }
    if (!trace || machine.cpu.interpreted || machine.soundCpu.interpreted)
        throw std::runtime_error("CP Changer audit failed or used an interpreter");
    std::printf("PUBLICITY_EDGE_SCAN_PASS region=%s mode=%s fields=%u interpreted=0/0\n",argv[3],argv[4],fields);
    return 0;
} catch (const std::exception& error) {
    std::fprintf(stderr,"PUBLICITY_EDGE_SCAN_ERROR %s\n",error.what());
    return 1;
}
