#include "../third_party/cps2recomp/video/mix_knockout.h"
#include "max/native_stage_view.h"
#include "native_game.h"
#include "hyper_palette_contract183.h"
#include "ro3_program.h"
#include "gold_program.h"
#include "alpha_program.h"
#include "alpha2_program.h"
#include "zero2alpha_program.h"
#include "gemfighter_program.h"
#include "mix_media.h"
#include "wide_rules.h"
#include "wide_hyper_max_sites.h"
#include "hyper_max_identity.h"
#include "hyper_max_versus.h"
#include "hyper_max_frame_guard.h"
#include "hyper_max_results.h"
#include "gold_dispatch_native.h"
#include "../third_party/cps2recomp/runtime/native.h"
#include "../third_party/cps2recomp/runtime/native_z80.h"
#include "../third_party/cps2recomp/runtime/game.h"
#include <sodium.h>
#include <array>
#include <cstring>
#include <fstream>
#include <stdexcept>

namespace cps2recomp { Game &TheGame() { static Game game; return game; } }
#ifdef ALPHA_COLLECTION_SFZ3MIX
namespace cps2recomp { extern const NativeCode k_sfz3mix_NativeCode; extern const Z80Code k_sfz3mix_Z80Code; }
#endif
#ifdef ALPHA_COLLECTION_UPPER
namespace cps2recomp { extern const NativeCode k_upper_NativeCode;extern const Z80Code k_upper_Z80Code; }
#endif
#ifdef ALPHA_COLLECTION_GOLD
namespace cps2recomp { extern const NativeCode k_gold_NativeCode;extern const Z80Code k_gold_Z80Code; }
#endif
#ifdef ALPHA_COLLECTION_HYPER
namespace cps2recomp { extern const NativeCode k_hyper_NativeCode; }
#endif
#ifdef ALPHA_COLLECTION_HYPER_MAX
namespace cps2recomp { extern const NativeCode k_hyper_max_NativeCode; }
#endif
#ifdef ALPHA_COLLECTION_ALPHA
namespace cps2recomp { extern const NativeCode k_alpha_NativeCode;extern const Z80Code k_alpha_Z80Code; }
#endif
#ifdef ALPHA_COLLECTION_ALPHA2
namespace cps2recomp { extern const NativeCode k_alpha2_NativeCode;extern const Z80Code k_gold_Z80Code; }
#endif
#ifdef ALPHA_COLLECTION_ZERO2ALPHA
namespace cps2recomp { extern const NativeCode k_zero2alpha_NativeCode;extern const Z80Code k_gold_Z80Code; }
#endif
#ifdef ALPHA_COLLECTION_GEMFIGHTER
namespace cps2recomp { extern const NativeCode k_gemfighter_NativeCode;extern const Z80Code k_gemfighter_Z80Code; }
#endif
namespace alpha {
namespace {
constexpr uint32_t hyperMaxModeCursor = 0xFF4201;
constexpr uint8_t hyperMaxVersusMode = 1;
constexpr uint32_t hyperMaxOptionTask = 0x01037E;
constexpr uint32_t hyperMaxOptionModule = 0x214AB0;
constexpr uint32_t hyperMaxVersionCheck = 0x080C36;
constexpr std::array<uint8_t, 6> originalHyperVersionCheck{0x41, 0xF9, 0x00, 0x0D, 0x62, 0x41};
constexpr uint32_t hyperMaxVersionCheckNext = hyperMaxVersionCheck + originalHyperVersionCheck.size();
constexpr uint32_t hyperMaxModeDirectionGuard = 0x3B71EE;
constexpr uint32_t hyperMaxModeConfirmGuard = 0x3B71FA;
constexpr std::array hyperMaxFighterModeGuards{
    std::pair{hyperMaxModeDirectionGuard, 0x65024240u},
    std::pair{hyperMaxModeConfirmGuard, 0x6504422Eu},
};
constexpr std::array hyperMaxVersusFighterStores{
    std::pair{0x018654u, 0x0503u},std::pair{0x018674u, 0x0903u},
    std::pair{0x018694u, 0x0D03u},std::pair{0x0186B4u, 0x1103u},
};
constexpr std::array hyperMaxModeDefaults{
    std::pair{0x00FE38u,0x422D00A9u}, // Cold title.
    std::pair{0x010158u,0x4EB90009u}, // Returning to the title.
    std::pair{0x0102A0u,0x102DC201u}, // Old state saved with Arcade selected.
};
// The MAX extension contains discrete ROM windows. The space between
// them still routes to CPS-2 hardware, including the reset stack RAM.
constexpr cps2recomp::Machine::ExtraProgramRange hyperMaxRomWindows[] = {
    {0x410000,0x4DA1A8},
    {0x4E8000,0x537220},
    {0x5D4000,0x6169B0},
    {0x710000,0x7CB578},
    {0x810000,0x84DEA8},
    {0x84E000,0x887228},
    {0x888000,0x8C1AEC},
    {0x8C2000,0x8FDEAC},
    {0x940000,0xC5B210},
    {0xC70000,0xC84000},
    {0xC84000,0xD0B188},
    {0xD0C000,0xF00000},
};
std::vector<uint8_t> read(const std::filesystem::path &path, size_t limit) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f || f.tellg() < 0 || static_cast<uint64_t>(f.tellg()) > limit)
        throw std::runtime_error("Missing or invalid game data: " + path.filename().string());
    std::vector<uint8_t> bytes(static_cast<size_t>(f.tellg())); f.seekg(0);
    f.read(reinterpret_cast<char *>(bytes.data()), bytes.size());
    if (!f) throw std::runtime_error("Incomplete game data"); return bytes;
}
void put32(uint8_t *p, uint32_t n) { for (unsigned i=0;i<4;++i) p[i]=n>>(i*8); }
uint32_t get32(const uint8_t *p) { return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24); }
#ifdef ALPHA_COLLECTION_SFZ3MIX
void loadMix(Assets &assets,const std::filesystem::path &directory) {
    auto &rom=assets.rom;
    crypto_hash_sha256_state identity;
    crypto_hash_sha256_init(&identity);
    auto load=[&](const MixRom &file) {
        auto bytes=read(directory/file.name,file.bytes);
        std::array<uint8_t,32> hash{},expected{};
        crypto_hash_sha256(hash.data(),bytes.data(),bytes.size());
        if(bytes.size()!=file.bytes || sodium_hex2bin(expected.data(),expected.size(),file.digest,64,nullptr,nullptr,nullptr) || hash!=expected)
            throw std::runtime_error(std::string("Wrong ")+mixVersionLabel+" data in "+file.name);
        crypto_hash_sha256_update(&identity,hash.data(),hash.size());
        return bytes;
    };
    rom.program=load(mixRoms[0]);
    rom.opcodes=rom.program;
    rom.soundProgram=load(mixRoms[1]);
    rom.samples=load(mixRoms[2]);
    rom.graphics.resize(mixRoms[3].bytes+mixRoms[4].bytes);
    // Each 2 MiB bank advances one address bit across the eight-byte lanes.
    constexpr size_t bankWords=0x200000/8;
    auto *output=rom.graphics.data();
    for (const auto &file:std::span(mixRoms).subspan<3>()) {
        const auto bytes=load(file);
        for(size_t base=0;base<bytes.size();base+=8*bankWords) {
            for(size_t word=0;word<bankWords;++word) {
                const size_t input=((word*2)&(bankWords-1))+(word/(bankWords/2));
                std::memcpy(output+8*word,bytes.data()+base+8*input,8);
            }
            output+=8*bankWords;
        }
    }
    crypto_hash_sha256_final(&identity,assets.identity.data());
    rom.board.cps2Turbo=true;
    assets.tables=directory/"tables";
    assets.mix=true;
}
#endif
}
Assets::Assets(const std::filesystem::path &sourceDirectory) {
    // Deferred music opens and game switches must retain the original data
    // root even if the host's current directory changes after construction.
    const auto directory=std::filesystem::absolute(sourceDirectory).lexically_normal();
    if(directory.filename()=="sfz3mix") {
#ifdef ALPHA_COLLECTION_SFZ3MIX
        loadMix(*this,directory);
        return;
#else
        throw std::runtime_error("This executable does not include the compiled MIX program");
#endif
    }
    rom.program=read(directory/"program.bin",0x400000); rom.opcodes=rom.program;
    if (rom.program.size()!=0x400000) throw std::runtime_error("Invalid native program size");
    std::array<uint8_t,32> programHash{}, expected{};
    crypto_hash_sha256(programHash.data(),rom.program.data(),rom.program.size());
    auto matches=[&](const char *sha){
        if(sodium_hex2bin(expected.data(),expected.size(),sha,64,nullptr,nullptr,nullptr))throw std::runtime_error("Invalid build identity");
        return programHash==expected;
    };
    if (matches(hyperMaxProgramSHA)) {
#ifdef ALPHA_COLLECTION_HYPER_MAX
        hyper = hyperMax = true;
#else
        throw std::runtime_error("This executable does not include the compiled HYPER MAX program");
#endif
    } else if(matches(gemfighterProgramSHA)){
#ifdef ALPHA_COLLECTION_GEMFIGHTER
        gemfighter=true;
#else
        throw std::runtime_error("This executable does not include Gem Fighter's compiled program");
#endif
    }else if(matches(alphaProgramSHA)){
#ifdef ALPHA_COLLECTION_ALPHA
        alpha1=true;
#else
        throw std::runtime_error("This executable does not include Alpha's compiled program");
#endif
    }else if(matches(alpha2ProgramSHA)){
#ifdef ALPHA_COLLECTION_ALPHA2
        alpha2=true;
#else
        throw std::runtime_error("This executable does not include Alpha 2's compiled program");
#endif
    }else if(matches(zero2alphaProgramSHA)){
#ifdef ALPHA_COLLECTION_ZERO2ALPHA
        zero2alpha=true;
#else
        throw std::runtime_error("This executable does not include Zero 2 Alpha's compiled program");
#endif
    }else if(matches("87a1a6cc6350ffe19d177678fd7fa533b2f62287f507e4e2f34b93ee218680ee")){
#ifdef ALPHA_COLLECTION_UPPER
        upper=true;
#else
        throw std::runtime_error("This executable does not include Upper's compiled program");
#endif
    }else if(matches(goldProgramSHA)){
#ifdef ALPHA_COLLECTION_GOLD
        gold=true;
#else
        throw std::runtime_error("This executable does not include Gold's compiled program");
#endif
    }else if(matches("e1a91fadc8214068c938e92673e1c74966fe0fc51bf6d1324535baeeb6bf22d9")){
#ifdef ALPHA_COLLECTION_HYPER
        hyper=true;
#else
        throw std::runtime_error("This executable does not include HYPER's compiled program");
#endif
    }else if(!matches("31181f6a6b8ca1fef3c6117113511dd3de42c31818d2942994ebbd7bb44c5598"))
        throw std::runtime_error("Game data does not match this native build");
    const size_t graphicsBytes = hyperMax ? 0x6000000 : 0x4000000;
    rom.graphics=read(directory/"graphics.bin",graphicsBytes);
    if(!hyper)rom.soundProgram=read(directory/"sound_program.bin",upper?0x48000:0x40000);
    const size_t sampleBytes=alpha1||alpha2Family()?0x400000:upper?0x1000000:0x800000;
    if(!hyper)rom.samples=read(directory/"samples.bin",sampleBytes);
    if (rom.graphics.size()!=graphicsBytes || (!hyper&&(rom.soundProgram.size()!=(upper?0x48000:0x40000) || rom.samples.size()!=sampleBytes)))
        throw std::runtime_error("Invalid native asset sizes");
    for(unsigned plane=0;plane<3;++plane){
        const size_t bytes=plane==2?512:64u<<plane;
        const uint32_t planeBases[]={0x3000000,0x3400000,0x3A00000};
        const uint32_t base=gemfighter?ResourceProfile::GemFighter().planeBases[plane]:alpha1?ResourceProfile::Alpha().planeBases[plane]:alpha2||zero2alpha?ResourceProfile::Alpha2().planeBases[plane]:upper||gold||hyper?planeBases[plane]:0x800000;
        const unsigned limit=std::min<size_t>(plane==2?0x4000:0x10000,(rom.graphics.size()-base)/bytes);
        bool found=false;
        for(unsigned code=0;code<limit;++code){
            auto first=rom.graphics.begin()+base+code*bytes;
            if(std::all_of(first,first+bytes,[](uint8_t p){return p==0xFF;})){
                transparentTiles[plane]=code;found=true;break;
            }
        }
        if(!found)throw std::runtime_error("Missing transparent source tile");
    }
    std::vector<uint8_t> extension;
    if(hasExtraProgram()){
        const size_t extensionBytes=hyperMax?0xAF0000:hyper?0x5C0000:upper||gold?0x500000:458036;
        extension=read(directory/(upper||gold||hyper?"program_extra.bin":"ext_a04000.bin"),extensionBytes);
        if(extension.size()!=extensionBytes)throw std::runtime_error("Invalid native resource size");
        external.program.resize(0xF00000-externalBase(),0xFF);
        std::copy(extension.begin(),extension.end(),external.program.begin()+(upper||gold||hyper?0:0x4000));
    }
    external.opcodes=external.program;
    tables=directory/"tables";
    if (hyper) hyperAudioDirectory = directory / "audio";
    if (hyperMax && std::filesystem::is_regular_file(directory/"voices.bin"))
        hyperMaxVoices = read(directory/"voices.bin",8*1024*1024);
    identity = readIdentity(extension, true);
    // Identity describes the supplied content. This instruction-only repair
    // preserves every guest address and snapshot layout, including old saves.
    if(!gemfighter&&!alpha1&&!alpha2&&!zero2alpha&&!upper&&!gold&&!hyper){correctRo3Program(rom.program);correctRo3ExtraProgram(external.program);}
    rom.opcodes=rom.program;external.opcodes=external.program;
}

std::array<uint8_t, 32> Assets::readIdentity(std::span<const uint8_t> extension, bool useMusicIndex) const {
    crypto_hash_sha256_state hash; crypto_hash_sha256_init(&hash);
    for (auto *bytes : {&rom.program,&rom.graphics,&rom.soundProgram,&rom.samples})
        crypto_hash_sha256_update(&hash,bytes->data(),bytes->size());
    crypto_hash_sha256_update(&hash,extension.data(),extension.size());
    std::vector<std::filesystem::path> files;
    for (auto &f:std::filesystem::directory_iterator(tables)) if(f.is_regular_file()) files.push_back(f.path());
    std::sort(files.begin(),files.end());
    for (auto &f:files) {
        auto name=f.filename().string(); auto bytes=read(f,4*1024*1024);
        crypto_hash_sha256_update(&hash,reinterpret_cast<const uint8_t *>(name.data()),name.size());
        crypto_hash_sha256_update(&hash,bytes.data(),bytes.size());
    }
    if(hyper && std::filesystem::is_directory(hyperAudioDirectory)){
        // The index participates in the identity below. Playback opens each
        // compressed stream on demand, regardless of the container format.
        const auto &audioDirectory = hyperAudioDirectory;
        if (hyperMax) crypto_hash_sha256_update(&hash,hyperMaxVoices.data(),hyperMaxVoices.size());
        const bool indexed = useMusicIndex && std::filesystem::is_regular_file(audioDirectory / "streams.json");
        std::vector<std::filesystem::path> audioFiles;
        for (const auto& file : std::filesystem::directory_iterator(audioDirectory)) {
            const auto format = file.path().extension();
            if (format == ".adx" || (indexed && format == ".aop")) continue;
            if (file.is_regular_file()) audioFiles.push_back(file.path());
        }
        std::sort(audioFiles.begin(),audioFiles.end());
        for(auto& f:audioFiles){auto name=f.filename().string();auto bytes=read(f,32*1024*1024);
            crypto_hash_sha256_update(&hash,reinterpret_cast<const uint8_t*>(name.data()),name.size());
            crypto_hash_sha256_update(&hash,bytes.data(),bytes.size());}
    }
    std::array<uint8_t, 32> digest{};
    crypto_hash_sha256_final(&hash,digest.data());
    return digest;
}

bool Assets::matchesSavedIdentity(std::span<const uint8_t, 32> saved) const {
    if (std::equal(identity.begin(),identity.end(),saved.begin())) return true;
    if (!hyper || !std::filesystem::is_regular_file(hyperAudioDirectory / "streams.json")) return false;
    // Older saves for an indexed compact installation included the music bytes
    // in their identity. Recompute that identity only when opening such a save.
    const auto original = readIdentity(external.program, false);
    return std::equal(original.begin(),original.end(),saved.begin());
}

NativeGame::NativeGame(std::shared_ptr<const Assets> value):assets(std::move(value)) { create(); }
void NativeGame::create() {
    resources.reset(); board=std::make_unique<cps2recomp::Machine>(assets->rom);
    if(assets->hasExtraProgram()){
        const std::span<const cps2recomp::Machine::ExtraProgramRange> windows =
            assets->hyperMax ? std::span<const cps2recomp::Machine::ExtraProgramRange>(hyperMaxRomWindows)
                             : std::span<const cps2recomp::Machine::ExtraProgramRange>{};
        board->SetExtraProgram(&assets->external,assets->externalBase(),windows);
    }
    board->cpuMode=cps2recomp::M68K::Mode::Native;
    board->soundMode=cps2recomp::Z80::Mode::Native;
#ifdef ALPHA_COLLECTION_SFZ3MIX
    if(assets->mix) {
        board->cpu.nativeCode=&cps2recomp::k_sfz3mix_NativeCode;
        board->soundCpu.nativeCode=&cps2recomp::k_sfz3mix_Z80Code;
        return;
    }
#endif
    board->cpu.nativeCode=&cps2recomp::kNativeCode;
#ifdef ALPHA_COLLECTION_UPPER
    if(assets->upper){board->cpu.nativeCode=&cps2recomp::k_upper_NativeCode;board->soundCpu.nativeCode=&cps2recomp::k_upper_Z80Code;}
#endif
#ifdef ALPHA_COLLECTION_GOLD
    if(assets->gold){board->cpu.nativeCode=&cps2recomp::k_gold_NativeCode;board->soundCpu.nativeCode=&cps2recomp::k_gold_Z80Code;}
#endif
#ifdef ALPHA_COLLECTION_HYPER
    if(assets->hyper&&!assets->hyperMax)board->cpu.nativeCode=&cps2recomp::k_hyper_NativeCode;
#endif
#ifdef ALPHA_COLLECTION_HYPER_MAX
    if(assets->hyperMax)board->cpu.nativeCode=&cps2recomp::k_hyper_max_NativeCode;
#endif
#ifdef ALPHA_COLLECTION_ALPHA
    if(assets->alpha1){board->cpu.nativeCode=&cps2recomp::k_alpha_NativeCode;board->soundCpu.nativeCode=&cps2recomp::k_alpha_Z80Code;}
#endif
#ifdef ALPHA_COLLECTION_ALPHA2
    if(assets->alpha2){board->cpu.nativeCode=&cps2recomp::k_alpha2_NativeCode;board->soundCpu.nativeCode=&cps2recomp::k_gold_Z80Code;}
#endif
#ifdef ALPHA_COLLECTION_ZERO2ALPHA
    if(assets->zero2alpha){board->cpu.nativeCode=&cps2recomp::k_zero2alpha_NativeCode;board->soundCpu.nativeCode=&cps2recomp::k_gold_Z80Code;}
#endif
#ifdef ALPHA_COLLECTION_GEMFIGHTER
    if(assets->gemfighter){board->cpu.nativeCode=&cps2recomp::k_gemfighter_NativeCode;board->soundCpu.nativeCode=&cps2recomp::k_gemfighter_Z80Code;}
#endif
    board->Reset(); board->video.indexObjectRows=assets->hyper;
    resources=std::make_unique<Ro3Resources>(*board,assets->tables,assets->gemfighter?ResourceProfile::GemFighter():assets->alpha1?ResourceProfile::Alpha():assets->alpha2||assets->zero2alpha?ResourceProfile::Alpha2():assets->hyperMax?ResourceProfile::HyperMax():assets->hyper?ResourceProfile::Hyper():assets->gold?ResourceProfile::Gold():assets->upper?ResourceProfile::Upper():ResourceProfile{},assets->hyperAudioDirectory,assets->hyperMaxVoices);
    if(assets->gemfighter&&!gemfighterPaletteData.empty())board->SetProgramData(0x172680,gemfighterPaletteData);
    if(assets->hyper&&!assets->hyperMax&&!hyperPaletteData.empty())board->SetProgramData(0x12b3a0,hyperPaletteData);
    if(assets->upper&&!upperPaletteData.empty())board->SetProgramData(0x18ce70,upperPaletteData);
    if(assets->isAlpha3()&&!alpha3PaletteData.empty())board->SetProgramData(0x1515f0,alpha3PaletteData);
    if(assets->alpha1&&!alphaPaletteData.empty())board->SetProgramData(0xfcd10,alphaPaletteData);
    if(assets->gold&&!goldPaletteData.empty())board->SetProgramData(0x2027d0,goldPaletteData);
    if(assets->alpha2&&!alpha2PaletteData.empty())board->SetProgramData(0x1ca740,alpha2PaletteData);
    if(assets->zero2alpha&&!zero2alphaPaletteData.empty())board->SetProgramData(0x1f6290,zero2alphaPaletteData);
    if (assets->hyperMax) {
        constexpr uint32_t navigationBase = 0x0C50B0;
        constexpr size_t nextFromExit = 7;
        constexpr size_t previousFromVersus = 16;
        const auto first = assets->rom.program.begin() + navigationBase;
        std::vector<uint8_t> navigation(first,first + 18);
        if (navigation[nextFromExit] != 0 || navigation[previousFromVersus] != 0)
            throw std::runtime_error("HYPER MAX title navigation table differs");
        // Skip the Arcade entry in both directions, retaining Training, Option and Exit.
        navigation[nextFromExit] = hyperMaxVersusMode;
        navigation[previousFromVersus] = 6;
        auto program=assets->rom.program;
        std::copy(navigation.begin(),navigation.end(),program.begin()+navigationBase);
        hyper_max_results::install(program);
        board->SetProgramData(0,program);
    }
    gemfighterRecordsReady=0;hyperSettingsReady=0;upperRecordsReady=0;goldRecordsReady=0;alphaRecordsReady=0;alpha2RecordsReady=0;zero2alphaRecordsReady=0;alpha3RecordsReady=0;originalOptionRequested=false;originalOptionExit=false;bindServices();
}
void NativeGame::bindServices(){
    if(assets->mix)return;
    if(!assets->hasArenaHooks()&&!assets->gemfighter){
        serviceMap.clear();board->cpu.ownHooked=nullptr;board->cpu.ownHookedSize=0;
        board->cpu.ownHook=nullptr;board->cpu.ownContext=nullptr;return;
    }
    constexpr uint32_t entry=goldSettingsEntry,done=goldSettingsDone,versus=goldVersusInitDone;
    auto &cpu=board->cpu;const auto &code=*cpu.nativeCode;
    serviceMap.assign(0x400000/2,0);
    auto add=[&](uint32_t pc){
        if(std::find(code.hooks,code.hooks+code.hookCount,pc)==code.hooks+code.hookCount)
            throw std::runtime_error("Native service site is missing; regenerate AOT with the retained game hook list");
        serviceMap[pc/2]=1;
    };
    if(assets->gold)for(auto pc:{entry,done,versus})add(pc);
    if(assets->gemfighter)for(auto [pc,word]:{std::pair{0x1c216u,0x4eb90000u},std::pair{0x1c228u,0x70014eb9u},
            std::pair{0x58d50u,0x41f9002cu},std::pair{0x58df4u,0x1b7c0001u},
            std::pair{0x58e4eu,0x4e756000u},std::pair{0x5a0acu,0x4e75102eu}}){
        const auto* p=assets->rom.program.data()+pc;
        if(((uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3])!=word)
            throw std::runtime_error("Gem Fighter original menu/service fingerprint differs");
        add(pc);
    }
    if (assets->hyperMax) {
        const auto* option = assets->rom.program.data() + hyperMaxOptionTask;
        if (option[0] != 0x61 || option[1] != 0 || option[2] != 0xB2 || option[3] != 0x8A)
            throw std::runtime_error("HYPER MAX Options task fingerprint differs");
        add(hyperMaxOptionTask);
        if (!std::equal(originalHyperVersionCheck.begin(), originalHyperVersionCheck.end(),
                        assets->rom.program.begin() + hyperMaxVersionCheck))
            throw std::runtime_error("HYPER MAX fighter version check fingerprint differs");
        add(hyperMaxVersionCheck);
        if (std::find(code.hooks, code.hooks + code.hookCount, hyperMaxVersionCheckNext) ==
            code.hooks + code.hookCount)
            throw std::runtime_error("HYPER MAX fighter version check continuation is missing");
        for (const auto& [pc, expected] : hyperMaxFighterModeGuards) {
            const auto* p = assets->rom.program.data() + pc;
            const uint32_t instruction = uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
            if (instruction != expected) throw std::runtime_error("HYPER MAX fighter mode guard fingerprint differs");
            add(pc);
        }
        for (const auto& [pc, slot] : hyperMaxVersusFighterStores) {
            const auto* p=assets->rom.program.data()+pc;
            const uint32_t instruction=uint32_t(p[0])<<24|uint32_t(p[1])<<16|uint32_t(p[2])<<8|p[3];
            if(instruction!=(0x1B500000u|slot))
                throw std::runtime_error("HYPER MAX versus fighter store fingerprint differs");
            add(pc);
        }
        for (const auto& [pc, expected] : hyperMaxModeDefaults) {
            const auto *p = assets->rom.program.data() + pc;
            const uint32_t instruction = uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
            if (instruction != expected) throw std::runtime_error("HYPER MAX title mode fingerprint differs");
            add(pc);
        }
        const auto *p = assets->rom.program.data() + hyperMaxFrameDispatch;
        const uint32_t instruction = uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
        if (instruction != hyperMaxFrameDispatchOpcode) throw std::runtime_error("HYPER MAX frame dispatch fingerprint differs");
        add(hyperMaxFrameDispatch);
        p = assets->rom.program.data() + hyperMaxReactionDispatch;
        const uint32_t reaction = uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
        if (reaction != hyperMaxReactionDispatchOpcode) throw std::runtime_error("HYPER MAX reaction dispatch fingerprint differs");
        add(hyperMaxReactionDispatch);
    }
    if(assets->hyper&&!assets->hyperMax)for(auto [pc,word]:{std::pair{0x9a6u,0x3b41051au},std::pair{0x9c2u,0x3b41091au},std::pair{0x9bd4u,0x6100b2d0u},std::pair{0x9be4u,0x70016100u},
            std::pair{0x1a16u,0x41f90025u},std::pair{0x1a76u,0x1b7c0001u},
            std::pair{0x1b26u,0x4e75082du},std::pair{0x282eu,0x4e756100u}}){
        const auto* p=assets->rom.program.data()+pc;
        if(((uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3])!=word)
            throw std::runtime_error("Hyper original menu/service fingerprint differs");
        add(pc);
    }
    if(assets->hyper&&!assets->hyperMax)for(auto [pc,word]:{std::pair{0x9b9cu,0x41f90021u},std::pair{0x9bceu,0x41f9005au},
            std::pair{0x9bdeu,0x4eb90000u},std::pair{0x19fcu,0x429542adu},std::pair{0x993au,0x6100813au}}){
        const auto* p=assets->rom.program.data()+pc;
        if(((uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3])!=word)
            throw std::runtime_error("Hyper original menu continuation differs");
    }
    if(assets->upper)for(auto [pc,word]:{std::pair{0x73bau,0x6100c0beu},std::pair{0x73c6u,0x70016100u},
            std::pair{0x9e524u,0x41f90023u},std::pair{0x9e5c8u,0x1b7c0001u},
            std::pair{0x9e640u,0x4e756000u},std::pair{0x9f5dau,0x4e75422du}}){
        const auto* p=assets->rom.program.data()+pc;
        if(((uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3])!=word)
            throw std::runtime_error("Upper original menu/service fingerprint differs");
        add(pc);
    }
    if(assets->upper)for(auto [pc,word]:{std::pair{0x73b4u,0x41f9005fu},std::pair{0x9e50au,0x429542adu},std::pair{0x70a8u,0x4eb90009u}}){
        const auto* p=assets->rom.program.data()+pc;
        if(((uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3])!=word)
            throw std::runtime_error("Upper original menu continuation differs");
    }
    if(assets->isAlpha3())for(auto [pc,word]:{std::pair{0x6fccu,0x6100c120u},std::pair{0x6fd8u,0x70016100u},
            std::pair{0x91d84u,0x41f90023u},std::pair{0x91e28u,0x1b7c0001u},
            std::pair{0x91eb4u,0x4e756000u},std::pair{0x92e2cu,0x4e75422du}}){
        const auto* p=assets->rom.program.data()+pc;
        if(((uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3])!=word)
            throw std::runtime_error("Alpha3 original menu/service fingerprint differs");
        add(pc);
    }
    if(assets->isAlpha3())for(auto [pc,word]:{std::pair{0x6fc6u,0x41f90057u},std::pair{0x91d6au,0x429542adu},std::pair{0x6cb6u,0x4eb90009u}}){
        const auto* p=assets->rom.program.data()+pc;
        if(((uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3])!=word)
            throw std::runtime_error("Alpha3 original menu continuation differs");
    }
    if(assets->gold)for(auto [pc,word]:{std::pair{0x79384u,0x4bf900ffu},std::pair{0x79390u,0x70014eb9u}}){
        const auto*p=assets->rom.program.data()+pc;
        if(((uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3])!=word)
            throw std::runtime_error("Gold original OPTION task fingerprint differs");
        add(pc);
    }
    if(assets->alpha2)for(auto [pc,word]:{std::pair{0x72b22u,0x1b7c0001u},std::pair{0x72baau,0x4e756000u},std::pair{0x738feu,0x4e75422du}}){
        const auto*p=assets->rom.program.data()+pc;
        if(((uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3])!=word)throw std::runtime_error("Alpha2 option-service fingerprint differs");
        add(pc);
    }
    if(assets->alpha2)for(auto [pc,word]:{std::pair{0x71f0eu,0x4bf900ffu},std::pair{0x71f1au,0x70014eb9u}}){
        const auto* p=assets->rom.program.data()+pc;
        if(((uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3])!=word)
            throw std::runtime_error("Alpha2 original OPTION task fingerprint differs");
        add(pc);
    }
    if(assets->alpha1)for(auto [pc,word]:{std::pair{0x470beu,0x4bf900ffu},std::pair{0x470cau,0x70014eb9u},
            std::pair{0x47d5eu,0x1b7c0001u},std::pair{0x47dacu,0x4e756000u},
            std::pair{0x47ca0u,0x429542adu},std::pair{0x48b6eu,0x4e75422du}}){
        const auto* p=assets->rom.program.data()+pc;
        if(((uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3])!=word)
            throw std::runtime_error("Alpha original option-service fingerprint differs");
        add(pc);
    }
    if(assets->zero2alpha)for(auto [pc,word]:{std::pair{0x77172u,0x4bf900ffu},std::pair{0x7717eu,0x70014eb9u},
            std::pair{0x77d78u,0x1b7c0001u},std::pair{0x77e00u,0x4e756000u},std::pair{0x78b2cu,0x4e75422du}}){
        const auto* p=assets->rom.program.data()+pc;
        if(((uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3])!=word)
            throw std::runtime_error("Zero2Alpha original option-service fingerprint differs");
        add(pc);
    }
    if(assets->gold)for(const auto &reader:gold_dispatch::readers){
        if(!std::equal(std::begin(reader.bytes),std::end(reader.bytes),assets->rom.program.begin()+reader.pc))
            throw std::runtime_error("Gold callback reader fingerprint differs");
        add(reader.pc);add(reader.next);
    }
    if(assets->hasArenaHooks())for(const auto &site:(assets->hyperMax ? std::span<const arena::Site>(arena::hyperMaxSites) : arena::sites(assets->upper,assets->gold,assets->hyper,assets->alpha2,assets->alpha1,assets->zero2alpha))){
        const auto *p=assets->rom.program.data()+site.pc;
        const uint32_t word=(uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3];
        if(word!=site.fingerprint)throw std::runtime_error("Wide arena instruction fingerprint differs");
        add(site.pc);
        if(std::find(code.hooks,code.hooks+code.hookCount,site.pc+4)==code.hooks+code.hookCount)
            throw std::runtime_error("Wide arena native continuation is missing");
    }
    cpu.ownHooked=serviceMap.data();cpu.ownHookedSize=0x400000;cpu.ownContext=this;
    cpu.ownHook=[](cps2recomp::M68K &c,uint32_t pc){
        auto &self=*const_cast<NativeGame*>(static_cast<const NativeGame*>(c.ownContext));
        if (self.assets->hyperMax) {
            for (const auto& [address,slot] : hyperMaxVersusFighterStores) {
                if(pc!=address)continue;
                // The Upper remap contains 48 entries. Older versions already
                // carry native fighter IDs and keep them for match loading.
                if((c.d[0]&0xffu)>=48)
                    c.a[0]=c.a[5]+slot;
                return false;
            }
            if (pc == hyperMaxVersionCheck) {
                // The selector tests the second version for the single-version sentinel.
                c.a[0] = hyperMaxVersions + 1;
                c.cycles += 12 + c.busWait * 3u;
                c.pc = hyperMaxVersionCheckNext;
                return true;
            }
            if (pc == hyperMaxModeDirectionGuard || pc == hyperMaxModeConfirmGuard) {
                const auto fighter = self.board->Read8(c.a[6] + 0x117);
                // The prior MAX graft disabled navigation and forced NORMAL here.
                // Take the existing carry branch so the selector keeps the chosen mode.
                if (fighter == 0x26 || fighter == 0x27 || fighter == 0x2D || fighter == 0x2E)
                    c.flagC = true;
                return false;
            }
            // The native task already returns to the title. The frontend pauses
            // it while the shared Hyper Options module handles input.
            if (pc == hyperMaxOptionTask && c.a[0] == hyperMaxOptionModule)
                self.originalOptionRequested = true;
            for (const auto& site : hyperMaxModeDefaults) {
                if (pc == site.first) {
                    if (self.board->Read8(hyperMaxModeCursor) == 0)
                        self.board->Write8(hyperMaxModeCursor,hyperMaxVersusMode);
                    return false;
                }
            }
        }
        if(self.assets->gemfighter&&pc==0x1c216){
            if(c.a[5]!=0xff8000||c.a[0]!=0x41a180)throw std::runtime_error("Unexpected Gem original OPTION task");
            // Park this native task in its own one-field yield loop while
            // the statically compiled original menu runs in the frontend.
            // Skip1C222's unrelated resident-return request.
            self.originalOptionRequested=true;c.pc=0x1c228;return true;
        }
        if(self.assets->gemfighter&&pc==0x1c228&&self.originalOptionExit){c.pc=0x58d36;return true;}
        if(self.assets->gemfighter&&pc==0x58d50&&self.originalOptionExit){
            self.originalOptionExit=false;c.pc=0x1bed6;return true;
        }
        if(self.assets->gemfighter&&(pc==0x58df4||pc==0x58e4e||pc==0x5a0ac)){
            if(c.a[5]!=0xff8000)throw std::runtime_error("Unexpected Gem option-service RAM base");
            if(pc!=0x5a0ac){self.gemfighterSettings.apply(*self.board);self.gemfighterSettings.applyVersus(*self.board);}
            else self.gemfighterSettings.applyVersus(*self.board);
            if(pc==0x58e4e)self.gemfighterRecordsReady=1;
        }
        if(self.assets->hyper&&(pc==0x9a6||pc==0x9c2)){
            if(c.a[5]!=0xff8000)throw std::runtime_error("Unexpected Hyper original controller RAM base");
            // Original e544 file23EB0..23ED0 maps engine Select0100 to
            // input-word8000. The selection task consumes this for roulette,
            // then separately restores Start from A5+62. Preserve that split.
            const unsigned player=pc==0x9a6?0:1;
            c.d[1]=(c.d[1]&0xffff7fffu)|((self.board->players[player]&cps2recomp::kCoin)?0x8000u:0u);
            return false; // Original MOVE.W and its flags/cycles still execute.
        }
        if(self.assets->hyper&&pc==0x9bd4&&c.a[0]==0x214ab0){
            if(c.a[5]!=0xff8000)throw std::runtime_error("Unexpected Hyper original OPTION RAM base");
            // The other original pointer5ACCC0 is STAFF credits: leave it alone.
            self.originalOptionRequested=true;c.pc=0x9bde;return true;
        }
        if(self.assets->hyper&&pc==0x9be4&&self.originalOptionExit){c.pc=0x19fc;return true;}
        if(self.assets->hyper&&pc==0x1a16&&self.originalOptionExit){
            self.originalOptionExit=false;c.pc=0x993a;return true;
        }
        if(self.assets->hyper&&(pc==0x1a76||pc==0x1b26||pc==0x282e)){
            if(c.a[5]!=0xff8000)throw std::runtime_error("Unexpected Hyper option-service RAM base");
            if(pc==0x1a76||pc==0x1b26){self.hyperSettings.apply(*self.board);self.hyperSettings.applyVersus(*self.board);}
            if(pc==0x1b26)self.hyperSettingsReady=1;
            if(pc==0x282e)self.hyperSettings.applyVersus(*self.board);
        }
        if(self.assets->upper&&pc==0x73ba){
            if(c.a[5]!=0xff8000||c.a[0]!=0x5f22e0)throw std::runtime_error("Unexpected Upper original OPTION task");
            self.originalOptionRequested=true;c.pc=0x73c2;return true;
        }
        if(self.assets->upper&&pc==0x73c6&&self.originalOptionExit){
            // Execute the original Exit's six CLR.L operations before its
            // original next-task continuation. No title-cursor forcing.
            c.pc=0x9e50a;return true;
        }
        if(self.assets->upper&&pc==0x9e524&&self.originalOptionExit){
            self.originalOptionExit=false;c.pc=0x70a8;return true;
        }
        if(self.assets->upper&&(pc==0x9e5c8||pc==0x9e640||pc==0x9f5da)){
            if(c.a[5]!=0xff8000)throw std::runtime_error("Unexpected Upper option-service RAM base");
            // The recovered wrapper contains a default-only secondary branch.
            // Complete the original data service at its return boundary too,
            // before exposing records-ready to the frontend.
            if(pc==0x9e5c8||pc==0x9e640){self.upperSettings.apply(*self.board);self.upperSettings.applyVersus(*self.board);}
            if(pc==0x9e640)self.upperRecordsReady=1;
            if(pc==0x9f5da)self.upperSettings.applyVersus(*self.board);
        }
        if(self.assets->isAlpha3()&&pc==0x6fcc){
            if(c.a[5]!=0xff8000||c.a[0]!=0x573e20)throw std::runtime_error("Unexpected Alpha3 original OPTION task");
            self.originalOptionRequested=true;c.pc=0x6fd4;return true;
        }
        if(self.assets->isAlpha3()&&pc==0x6fd8&&self.originalOptionExit){
            // Execute the original Exit's six CLR.L operations before its
            // original next-task continuation. No title-cursor forcing.
            c.pc=0x91d6a;return true;
        }
        if(self.assets->isAlpha3()&&pc==0x91d84&&self.originalOptionExit){
            self.originalOptionExit=false;c.pc=0x6cb6;return true;
        }
        if(self.assets->isAlpha3()&&(pc==0x91e28||pc==0x91eb4||pc==0x92e2c)){
            if(c.a[5]!=0xff8000)throw std::runtime_error("Unexpected Alpha3 option-service RAM base");
            // The recovered wrapper contains a default-only secondary branch.
            // Complete the original data service at its return boundary too,
            // before exposing records-ready to the frontend.
            if(pc==0x91e28||pc==0x91eb4){self.alpha3Settings.apply(*self.board);self.alpha3Settings.applyVersus(*self.board);}
            if(pc==0x91eb4)self.alpha3RecordsReady=1;
            if(pc==0x92e2c)self.alpha3Settings.applyVersus(*self.board);
        }
        if(self.assets->gold&&pc==0x79384)self.originalOptionRequested=true;
        if(self.assets->gold&&pc==0x79390&&self.originalOptionExit){
            self.originalOptionExit=false;c.pc=0x79f30;return true;
        }
        if(self.assets->alpha2&&pc==0x71f0e)self.originalOptionRequested=true;
        if(self.assets->alpha2&&pc==0x71f1a&&self.originalOptionExit){
            self.originalOptionExit=false;c.pc=0x72a58;return true;
        }
        if(self.assets->alpha1&&pc==0x470be)self.originalOptionRequested=true;
        if(self.assets->alpha1&&pc==0x470ca&&self.originalOptionExit){
            self.originalOptionExit=false;c.pc=0x47ca0;return true;
        }
        if(self.assets->alpha1&&(pc==0x47d5e||pc==0x47dac||pc==0x48b6e)){
            if(c.a[5]!=0xff8000)throw std::runtime_error("Unexpected Alpha option-service RAM base");
            if(pc==0x47d5e){self.alphaSettings.apply(*self.board);self.alphaSettings.applyVersus(*self.board);}
            if(pc==0x47dac)self.alphaRecordsReady=1;
            if(pc==0x48b6e)self.alphaSettings.applyVersus(*self.board);
        }
        if(self.assets->zero2alpha&&pc==0x77172)self.originalOptionRequested=true;
        if(self.assets->zero2alpha&&pc==0x7717e&&self.originalOptionExit){
            self.originalOptionExit=false;c.pc=0x77cbe;return true;
        }
        if(self.assets->zero2alpha&&(pc==0x77d78||pc==0x77e00||pc==0x78b2c)){
            if(c.a[5]!=0xff8000)throw std::runtime_error("Unexpected Zero2Alpha option-service RAM base");
            if(pc==0x77d78){self.zero2alphaSettings.apply(*self.board);self.zero2alphaSettings.applyVersus(*self.board);}
            if(pc==0x77e00)self.zero2alphaRecordsReady=1;
            if(pc==0x78b2c)self.zero2alphaSettings.applyVersus(*self.board);
        }
        if(self.assets->gold&&(pc==entry||pc==done||pc==versus)){
            if(c.a[5]!=0xFF8000)throw std::runtime_error("Unexpected Gold option-service RAM base");
            if(pc==entry){self.goldSettings.apply(*self.board);self.goldSettings.applyVersus(*self.board);}
            if(pc==done)self.goldRecordsReady=1;
            if(pc==versus)self.goldSettings.applyVersus(*self.board);
        }
        if(self.assets->alpha2&&(pc==0x72b22||pc==0x72baa||pc==0x738fe)){
            if(c.a[5]!=0xff8000)throw std::runtime_error("Unexpected Alpha2 option-service RAM base");
            if(pc==0x72b22){self.alpha2Settings.apply(*self.board);self.alpha2Settings.applyVersus(*self.board);}
            if(pc==0x72baa)self.alpha2RecordsReady=1;
            if(pc==0x738fe)self.alpha2Settings.applyVersus(*self.board);
        }
        if(self.assets->gold&&gold_dispatch::apply(c,pc))return true;
        if (self.assets->hyperMax && pc == hyperMaxFrameDispatch) return rejectInvalidHyperMaxFrame(c);
        if (self.assets->hyperMax && pc == hyperMaxReactionDispatch) return useDefaultHyperMaxReaction(c);
        if(self.wideArena&&self.assets->hasArenaHooks())for(const auto &site:(self.assets->hyperMax ? std::span<const arena::Site>(arena::hyperMaxSites) : arena::sites(self.assets->upper,self.assets->gold,self.assets->hyper,self.assets->alpha2,self.assets->alpha1,self.assets->zero2alpha))){
            if(site.pc!=pc)continue;
            const int stage=self.board->Read16(self.assets->alpha1?0xFFAE00:0xFF8100)/2;
            // MAX keeps native fighter limits in the middle of the 512-column
            // picture. Let the original KeepIn, pair and throw instructions
            // run as one group. Keep the wide camera and all object visibility
            // and lifetime checks. Each program has independently pinned PCs.
            // Keep the per-program retail fighter comparisons. The stage
            // limits, object lifetime and offscreen culling still use 512.
            if(self.assets->alpha1 || self.assets->alpha2Family()){
                constexpr std::array<uint32_t,5> alpha{0x010D50,0x010D9C,0x010E08,0x010E26,0x010E2C};
                constexpr std::array<uint32_t,5> alpha2{0x04B198,0x04B1E2,0x04B252,0x04B270,0x04B276};
                constexpr std::array<uint32_t,5> zero2{0x03BA00,0x03BA4A,0x03BABA,0x03BAD8,0x03BADE};
                constexpr std::array<uint32_t,5> gold{0x03BBCE,0x03BC18,0x03BC88,0x03BCA6,0x03BCAC};
                const auto& bounds=self.assets->alpha1?alpha:self.assets->gold?gold:self.assets->zero2alpha?zero2:alpha2;
                if(std::find(bounds.begin(),bounds.end(),pc)!=bounds.end())return false;
            }
            if(self.assets->isAlpha3()){
                constexpr std::array<uint32_t,9> fighterSites{
                    0x04806C,0x048084,0x048120,0x04813E,0x048144,0x075EE8,0x075EFA,0x07885E,0x078870};
                if(std::find(fighterSites.begin(),fighterSites.end(),pc)!=fighterSites.end())return false;
            }
            if(self.assets->upper){
                // Anthology Upper has its own program offsets. Retain native
                // limits for single, paired and held fighters as a unit.
                constexpr std::array<uint32_t,9> upperFighterSites{
                    0x052702,0x05271A,0x0527B6,0x0527D4,0x0527DA,0x08170E,0x081720,0x084080,0x084092};
                if(std::find(upperFighterSites.begin(),upperFighterSites.end(),pc)!=upperFighterSites.end())return false;
            }
            if(self.assets->hyper){
                constexpr std::array<uint32_t,9> standardFighterSites{
                    0x05C536,0x05C548,0x05FB26,0x05FB38,0x06CF6C,0x06CF84,0x06D028,0x06D046,0x06D04C};
                constexpr std::array<uint32_t,9> maxFighterSites{
                    0x062F3C,0x062F4E,0x066650,0x066662,0x073BCE,0x073BE6,0x073C8A,0x073CA8,0x073CAE};
                const auto &fighterSites=self.assets->hyperMax?maxFighterSites:standardFighterSites;
                if(std::find(fighterSites.begin(),fighterSites.end(),pc)!=fighterSites.end())return false;
            }
            // Standard's version table maps arena 1 to the waterfall.
            // The fan build can also load Ken's resort at the same index.
            const bool classicHyper=(self.assets->hyper&&!self.assets->hyperMax&&stage==1) ||
                arena::usesHyperArenas(c,stage,self.assets->hyper);
            auto limits=arena::battleTravel(stage,self.assets->alpha2Family(),self.assets->alpha1,classicHyper);
            // In the two MAX arenas where the inherited wall excludes the
            // opening camera, keep the original midpoint through FIGHT.
            // These maps already draw that view during the introduction.
            if(self.assets->hyperMax&&!classicHyper){
                if(stage==1)limits.left=128;   // Ken, 448 instead of 494
                if(stage==12)limits.right=128; // Dan, 448 instead of 442
            }
            if(self.assets->isAlpha3() && (site.op==arena::Op::CameraBegin ||
               site.op==arena::Op::RightEnd || site.op==arena::Op::LeftEnd)){
                const int low=self.board->Read16(0xFF82C4), high=self.board->Read16(0xFF82C6);
                if(high>low){
                    int left,right;
                    alpha_max_stage_camera_bounds(stage,low,high,&left,&right);
                    limits.left=left-low-limits.wing;
                    limits.right=high-right-limits.wing;
                }
            }
            return arena::execute(c,site,limits);
        }
        return false; // retain the recovered service's instruction/return flow
    };
}
void NativeGame::select(std::shared_ptr<const Assets> value){
    NativeGame replacement(std::move(value));
    assets.swap(replacement.assets);board.swap(replacement.board);resources.swap(replacement.resources);settings=replacement.settings;
    gemfighterSettings=replacement.gemfighterSettings;gemfighterPaletteData.swap(replacement.gemfighterPaletteData);gemfighterRecordsReady=replacement.gemfighterRecordsReady;
    hyperSettings=replacement.hyperSettings;hyperPaletteData.swap(replacement.hyperPaletteData);hyperSettingsReady=replacement.hyperSettingsReady;
    upperSettings=replacement.upperSettings;upperPaletteData.swap(replacement.upperPaletteData);upperRecordsReady=replacement.upperRecordsReady;
    alpha3Settings=replacement.alpha3Settings;alpha3PaletteData.swap(replacement.alpha3PaletteData);alpha3RecordsReady=replacement.alpha3RecordsReady;
    alphaSettings=replacement.alphaSettings;alphaPaletteData.swap(replacement.alphaPaletteData);alphaRecordsReady=replacement.alphaRecordsReady;
    goldSettings=replacement.goldSettings;goldPaletteData.swap(replacement.goldPaletteData);goldRecordsReady=replacement.goldRecordsReady;alpha2Settings=replacement.alpha2Settings;alpha2PaletteData.swap(replacement.alpha2PaletteData);alpha2RecordsReady=replacement.alpha2RecordsReady;zero2alphaSettings=replacement.zero2alphaSettings;zero2alphaPaletteData.swap(replacement.zero2alphaPaletteData);zero2alphaRecordsReady=replacement.zero2alphaRecordsReady;wideArena=replacement.wideArena;originalOptionRequested=false;originalOptionExit=false;bindServices();
}
void NativeGame::reset(uint64_t) { create(); } // game's recovered initialization determines its RNG
void NativeGame::options(const GameOptions &value) {
    if(!value.valid())throw std::runtime_error("Invalid game options");
    settings=value;
    if(assets->hyper){
        std::copy_n(value.values.begin(),5,hyperSettings.values.begin());
        std::copy_n(value.values.begin()+7,2,hyperSettings.versus.begin());
        for(unsigned i=0;i<3;++i)hyperSettings.extra[i]=(hyperSettings.extra[i]&~GameOptions::maximum[9+i])|value.values[9+i];
    }
    if(assets->upper){
        std::copy_n(value.values.begin(),7,upperSettings.values.begin());
        std::copy_n(value.values.begin()+7,2,upperSettings.versus.begin());
        for(unsigned i=0;i<3;++i)upperSettings.extra[i]=(upperSettings.extra[i]&~GameOptions::maximum[9+i])|value.values[9+i];
    }    if(assets->isAlpha3()){
        std::copy_n(value.values.begin(),7,alpha3Settings.values.begin());
        std::copy_n(value.values.begin()+7,2,alpha3Settings.versus.begin());
        for(unsigned i=0;i<3;++i)alpha3Settings.extra[i]=(alpha3Settings.extra[i]&~GameOptions::maximum[9+i])|value.values[9+i];
    }
}
void NativeGame::gemfighterOptions(const GemFighterOptions& value){
    if(!assets->gemfighter||!value.valid())throw std::runtime_error("Invalid Gem Fighter game options");
    gemfighterSettings=value;
}
void NativeGame::gemfighterPalettes(const std::vector<uint8_t>& bytes){
    if(!assets->gemfighter||bytes.size()!=7680)throw std::runtime_error("Invalid original Gem Fighter palette table");
    for(unsigned i=0;i<bytes.size();++i)if(i%640>=30&&bytes[i]!=assets->rom.program[0x172680+i])
        throw std::runtime_error("Gem Fighter palette changed an immutable original byte");
    board->SetProgramData(0x172680,bytes);gemfighterPaletteData=bytes;
}
void NativeGame::hyperOptions(const HyperOptions& value){
    if(!assets->hyper||!value.valid())throw std::runtime_error("Invalid Hyper game options");
    hyperSettings=value;std::copy(value.values.begin(),value.values.end(),settings.values.begin());
    std::copy(value.versus.begin(),value.versus.end(),settings.values.begin()+7);
    for(unsigned i=0;i<3;++i)settings.values[9+i]=value.extra[i]&GameOptions::maximum[9+i];
}
void NativeGame::hyperPalettes(const std::vector<uint8_t>& bytes){
    if(!assets->hyper||assets->hyperMax||bytes.size()!=0x11800)throw std::runtime_error("Invalid original Hyper palette table");
    std::array<uint8_t,0x11800> mutableBytes{};
    for(auto offset:hyperPaletteOffsets183)std::fill_n(mutableBytes.begin()+offset,30,1);
    for(unsigned i=0;i<bytes.size();++i)if(!mutableBytes[i]&&bytes[i]!=assets->rom.program[0x12b3a0+i])
        throw std::runtime_error("Hyper palette changed an immutable original byte");
    board->SetProgramData(0x12b3a0,bytes);hyperPaletteData=bytes;
}
void NativeGame::upperOptions(const UpperOptions& value){
    if(!assets->upper||!value.valid())throw std::runtime_error("Invalid Upper game options");
    upperSettings=value;std::copy(value.values.begin(),value.values.end(),settings.values.begin());
    std::copy(value.versus.begin(),value.versus.end(),settings.values.begin()+7);
    for(unsigned i=0;i<3;++i)settings.values[9+i]=value.extra[i]&GameOptions::maximum[9+i];
}
void NativeGame::upperPalettes(const std::vector<uint8_t>& bytes){
    if(!assets->upper||bytes.size()!=0x8750
        ||!std::equal(bytes.begin()+0x780,bytes.begin()+0x7d0,assets->rom.program.begin()+0x18d5f0))
        throw std::runtime_error("Invalid original Upper offset-table palette");
    board->SetProgramData(0x18ce70,bytes);upperPaletteData=bytes;
}
void NativeGame::alpha3Options(const Alpha3Options& value){
    if(!assets->isAlpha3()||!value.valid())throw std::runtime_error("Invalid Alpha3 game options");
    alpha3Settings=value;std::copy(value.values.begin(),value.values.end(),settings.values.begin());
    std::copy(value.versus.begin(),value.versus.end(),settings.values.begin()+7);
    for(unsigned i=0;i<3;++i)settings.values[9+i]=value.extra[i]&GameOptions::maximum[9+i];
}
void NativeGame::alpha3Palettes(const std::vector<uint8_t>& bytes){
    if(!assets->isAlpha3()||bytes.size()!=0x6940
        ||!std::equal(bytes.begin(),bytes.begin()+64,assets->rom.program.begin()+0x1515f0))
        throw std::runtime_error("Invalid original Alpha3 offset-table palette");
    board->SetProgramData(0x1515f0,bytes);alpha3PaletteData=bytes;
}
void NativeGame::alphaOptions(const AlphaOptions& value){if(!assets->alpha1||!value.valid())throw std::runtime_error("Invalid Alpha game options");alphaSettings=value;}
void NativeGame::alphaPalettes(const std::vector<uint8_t>& bytes){
    if(!assets->alpha1||bytes.size()!=13*1024)throw std::runtime_error("Invalid original Alpha palette table");
    board->SetProgramData(0xfcd10,bytes);alphaPaletteData=bytes;
}
void NativeGame::goldOptions(const GoldOptions &value){
    if(!assets->gold||!value.valid())throw std::runtime_error("Invalid Gold game options");
    goldSettings=value;
}
void NativeGame::goldPalettes(const std::vector<uint8_t>& bytes){
    if(!assets->gold||bytes.size()!=31*960)throw std::runtime_error("Invalid original Gold palette table");
    board->SetProgramData(0x2027d0,bytes);goldPaletteData=bytes;
}
void NativeGame::alpha2Options(const Alpha2Options &value){if(!assets->alpha2||!value.valid())throw std::runtime_error("Invalid Alpha2 game options");alpha2Settings=value;}
void NativeGame::alpha2Palettes(const std::vector<uint8_t>& bytes){
    if(!assets->alpha2||bytes.size()!=24*960)throw std::runtime_error("Invalid original Alpha2 palette table");
    board->SetProgramData(0x1ca740,bytes);alpha2PaletteData=bytes;
}
void NativeGame::zero2alphaOptions(const Zero2AlphaOptions& value){if(!assets->zero2alpha||!value.valid())throw std::runtime_error("Invalid Zero2Alpha game options");zero2alphaSettings=value;}
void NativeGame::zero2alphaPalettes(const std::vector<uint8_t>& bytes){
    if(!assets->zero2alpha||bytes.size()!=30*960)throw std::runtime_error("Invalid original Zero2Alpha palette table");
    board->SetProgramData(0x1f6290,bytes);zero2alphaPaletteData=bytes;
}
bool NativeGame::recordsReady(){return assets->gemfighter?bool(gemfighterRecordsReady):assets->hasRecordOverlay()&&(assets->upper?bool(upperRecordsReady):assets->isAlpha3()?bool(alpha3RecordsReady):assets->alpha1?bool(alphaRecordsReady):assets->gold?bool(goldRecordsReady):assets->alpha2?bool(alpha2RecordsReady):assets->zero2alpha?bool(zero2alphaRecordsReady):board->Read16(0xFF8000)==4);}
bool NativeGame::previewRequest(std::span<const uint8_t> bytes){
    if(bytes.size()!=16)throw std::runtime_error("Invalid sound request");
    if(!assets->hyper)return board->LeaveSoundRequest(bytes.data());
    std::copy(bytes.begin(),bytes.end(),board->soundRam);resources->AudioCommand();return true;
}
void NativeGame::previewAudioFrame(){
    if(assets->hyper){++board->frame;resources->AudioFrame();}
    else board->RunAudioFrame();
}
rhk::net::Output NativeGame::step(rhk::net::Pads pads) {
    board->players[0]=pads.p1&0xFFF; board->players[1]=pads.p2&0xFFF;
    if(assets->mix&&board->Read16(0xFF8000)==0x10&&!board->Read8(0xFF809C)){
        // MIX's title uses these three fields for its free-play setting.
        board->Write8(0xFF809C,1);
        board->Write16(0xFF8072,0x0101);
        board->Write16(0xFF807A,0x0101);
    }
    if (assets->hyperMax) {
        if (board->Read16(0xFF8000) == 4) {
            hyperSettings.apply(*board);
            hyperSettings.applyVersus(*board);
        }
        applyHyperMaxComSelection(*board, hyperMaxSelectorGrid, hyperMaxVersions);
    }
    if(assets->hasOptionOverlay()&&!assets->gold&&!assets->alpha2&&!assets->isAlpha3()&&!assets->upper&&!assets->hyper)settings.applyAtMenu(*board,assets->upper,assets->hyper);
    auto &introStripe=board->video.scrollColumnMask[2];
    struct RestoreColumns {
        unsigned &columnMask;
        const unsigned saved;
        ~RestoreColumns(){columnMask=saved;}
    } restoreColumns{introStripe,introStripe};
    if(assets->alpha2Family()){
        const unsigned main=board->Read16(0xff8000);
        if((main==0x10||main==0x28)&&board->Read16(0xff8004)==2)
            introStripe=15; // The original purple plate repeats every sixteen 32-dot cells.
    }
    if(assets->mix && board->drawing && board->Read16(0xff8000)==2 &&
       board->Read16(0xff8004)==4 && board->Read16(0xff8008)==6 &&
       board->Read16(0xff800c)>=8){
        const cps2recomp::MixKnockout scope{&board->video,board->frame};
        const cps2recomp::MixKnockout::Bind bind(scope);
        board->RunFrame();
    }else board->RunFrame();
    if(resources)resources->AudioFrame();
    if(assets->hasOptionOverlay()&&!assets->gold&&!assets->alpha2&&!assets->isAlpha3()&&!assets->upper&&!assets->hyper)settings.applyAtMenu(*board,assets->upper,assets->hyper);
    rhk::net::Output out; out.audio=std::move(board->audio); board->audio.clear(); return out;
}
rhk::net::Bytes NativeGame::save() const {
    std::vector<uint8_t> payload; cps2recomp::Archive ar(payload,true);
    board->Serialize(ar); if(resources)resources->Serialize(ar);
    auto optionBytes=settings.values; ar.Pod(optionBytes);
    if(assets->gemfighter){auto value=gemfighterSettings;auto ready=gemfighterRecordsReady;
        ar.Pod(value.values);ar.Pod(value.extra);ar.Pod(value.versus);ar.Pod(value.playerWords);ar.Pod(value.nativeMode);ar.Pod(ready);}
    if(assets->hyper){auto value=hyperSettings;auto ready=hyperSettingsReady;
        ar.Pod(value.values);ar.Pod(value.opaqueSelectors);ar.Pod(value.secondary);ar.Pod(value.extra);ar.Pod(value.versus);ar.Pod(ready);}
    if(assets->upper){auto values=upperSettings.values;auto extra=upperSettings.extra;auto versus=upperSettings.versus;
        auto secondary=upperSettings.secondary;auto ready=upperRecordsReady;ar.Pod(values);ar.Pod(extra);ar.Pod(versus);ar.Pod(secondary);ar.Pod(ready);}
    if(assets->isAlpha3()){auto values=alpha3Settings.values;auto extra=alpha3Settings.extra;auto versus=alpha3Settings.versus;
        auto secondary=alpha3Settings.secondary;auto ready=alpha3RecordsReady;ar.Pod(values);ar.Pod(extra);ar.Pod(versus);ar.Pod(secondary);ar.Pod(ready);}
    if(assets->gold){auto values=goldSettings.values;auto extra=goldSettings.extra;auto ready=goldRecordsReady;
        ar.Pod(values);ar.Pod(extra);ar.Pod(ready);auto versus=goldSettings.versus;ar.Pod(versus);}
    if(assets->alpha2){auto values=alpha2Settings.values;auto extra=alpha2Settings.extra;auto versus=alpha2Settings.versus;auto ready=alpha2RecordsReady;ar.Pod(values);ar.Pod(extra);ar.Pod(versus);ar.Pod(ready);}
    if(assets->zero2alpha){auto values=zero2alphaSettings.values;auto extra=zero2alphaSettings.extra;auto versus=zero2alphaSettings.versus;auto ready=zero2alphaRecordsReady;ar.Pod(values);ar.Pod(extra);ar.Pod(versus);ar.Pod(ready);}
    if(assets->alpha1){auto values=alphaSettings.values;auto extra=alphaSettings.extra;auto versus=alphaSettings.versus;auto ready=alphaRecordsReady;ar.Pod(values);ar.Pod(extra);ar.Pod(versus);ar.Pod(ready);}
    auto arena=wideArena;ar.Pod(arena);
    if(assets->gemfighter){auto colors=gemfighterPaletteData;ar.Vec(colors);uint8_t request=originalOptionRequested,exit=originalOptionExit;
        ar.Pod(request);ar.Pod(exit);auto secret=gemfighterSettings.secret;ar.Pod(secret);resources->SerializeGemFighterVideo(ar);}
    if(assets->hyper){auto colors=hyperPaletteData;ar.Vec(colors);uint8_t request=originalOptionRequested,exit=originalOptionExit;
        ar.Pod(request);ar.Pod(exit);auto value=hyperSettings;ar.Pod(value.secret);ar.Pod(value.playerSecret);ar.Pod(value.playerMasks);ar.Pod(value.secretMode);}
    if(assets->upper){auto colors=upperPaletteData;ar.Vec(colors);uint8_t request=originalOptionRequested,exit=originalOptionExit;
        ar.Pod(request);ar.Pod(exit);auto secret=upperSettings.secret;ar.Pod(secret);}
    if(assets->isAlpha3()){auto colors=alpha3PaletteData;ar.Vec(colors);uint8_t request=originalOptionRequested,exit=originalOptionExit;
        ar.Pod(request);ar.Pod(exit);auto secret=alpha3Settings.secret;ar.Pod(secret);}
    if(assets->gold){auto colors=goldPaletteData;ar.Vec(colors);
        uint8_t request=originalOptionRequested,exit=originalOptionExit;ar.Pod(request);ar.Pod(exit);
        auto secret=goldSettings.secret;auto tail=goldSettings.nativeExtraTail;ar.Pod(secret);ar.Pod(tail);}
    if(assets->alpha2){auto colors=alpha2PaletteData;ar.Vec(colors);
        uint8_t request=originalOptionRequested,exit=originalOptionExit;ar.Pod(request);ar.Pod(exit);
        auto secret=alpha2Settings.secret;ar.Pod(secret);}
    if(assets->zero2alpha){auto colors=zero2alphaPaletteData;ar.Vec(colors);
        uint8_t request=originalOptionRequested,exit=originalOptionExit;ar.Pod(request);ar.Pod(exit);
        auto secret=zero2alphaSettings.secret;ar.Pod(secret);}
    if(assets->alpha1){auto colors=alphaPaletteData;ar.Vec(colors);
        uint8_t request=originalOptionRequested,exit=originalOptionExit;ar.Pod(request);ar.Pod(exit);
        auto secret=alphaSettings.secret;auto bgm=alphaSettings.bgmVersion;ar.Pod(secret);ar.Pod(bgm);}
    if (!ar.Ok() || payload.size()>8*1024*1024) throw std::runtime_error("Snapshot size invalid");
    rhk::net::Bytes out(80+payload.size());
    std::memcpy(out.data(),"ALPHAST1",8); put32(out.data()+8,assets->mix?19:assets->gold?10:assets->alpha2?11:assets->zero2alpha?12:assets->alpha1?13:assets->isAlpha3()?14:assets->upper?15:assets->hyper?16:assets->gemfighter?18:6); put32(out.data()+12,payload.size());
    std::copy(assets->identity.begin(),assets->identity.end(),out.begin()+16);
    crypto_hash_sha256(out.data()+48,payload.data(),payload.size());
    std::copy(payload.begin(),payload.end(),out.begin()+80); return out;
}
void NativeGame::load(std::span<const uint8_t> incoming) {
    const auto version=incoming.size()>=12?get32(incoming.data()+8):0;
    const bool compatible=assets->mix?version==19:version>=1&&version<=3||version==6
        ||assets->gold&&(version==4||version==5||version==8||version==9||version==10)
        ||assets->alpha2&&(version==7||version==11)
        ||assets->zero2alpha&&version==12
        ||assets->alpha1&&version==13
        ||assets->isAlpha3()&&version==14
        ||assets->upper&&version==15
        ||assets->hyper&&version==16
        ||assets->gemfighter&&(version==17||version==18);
    if (incoming.size()<80 || std::memcmp(incoming.data(),"ALPHAST1",8) || !compatible ||
        incoming.size()-80!=get32(incoming.data()+12) || incoming.size()>8*1024*1024+80)
        throw std::runtime_error("Incompatible save state");
    std::array<uint8_t,32> hash;
    crypto_hash_sha256(hash.data(),incoming.data()+80,incoming.size()-80);
    if (!std::equal(hash.begin(),hash.end(),incoming.begin()+48)) throw std::runtime_error("Corrupt save state");
    if (!assets->matchesSavedIdentity(incoming.subspan<16, 32>()))
        throw std::runtime_error("Incompatible save state");
    std::vector<uint8_t> payload(incoming.begin()+80,incoming.end());
    // Decode transactionally so a rejected file cannot damage the current match.
    NativeGame replacement(assets);
    cps2recomp::Archive ar(payload,false);
    replacement.board->Serialize(ar);
    if(replacement.resources)replacement.resources->Serialize(ar,get32(incoming.data()+8)>=3);
    if(get32(incoming.data()+8)>=2)ar.Pod(replacement.settings.values);
    if(assets->gemfighter){
        auto& value=replacement.gemfighterSettings;
        if(version>=17){ar.Pod(value.values);ar.Pod(value.extra);ar.Pod(value.versus);ar.Pod(value.playerWords);ar.Pod(value.nativeMode);ar.Pod(replacement.gemfighterRecordsReady);}
        else{
            replacement.gemfighterRecordsReady=replacement.board->Read8(0xff8119)==1;
            if(replacement.gemfighterRecordsReady){
                GemFighterOptions recovered;auto& machine=*replacement.board;bool representable=true;
                for(unsigned i=0;i<6;i++){auto raw=machine.Read8(GemFighterOptions::addresses[i]);if(i==4){representable&=raw>=1;if(raw)--raw;}recovered.values[i]=raw;}
                for(unsigned i=0;i<3;i++)recovered.extra[i]=machine.Read8((0xff548fu+i)^1u);
                for(unsigned i=0;i<8;i++)recovered.secret[i]=machine.Read8((0xff5462u+i)^1u);
                for(unsigned word=0;word<2;word++)for(unsigned i=0;i<4;i++)recovered.playerWords[word]|=uint32_t(machine.Read8((0xff546cu+word*4+i)^1u))<<(i*8);
                recovered.nativeMode=machine.Read8(0xff548c);recovered.versus={machine.Read8(0xff5411),machine.Read8(0xff5410)};
                // Older Gem states predate working native options. Preserve
                // their RAM exactly; recover typed fields only when valid.
                if(representable&&recovered.valid())value=recovered;
            }
        }
    }
    if(assets->hyper){
        if(version==16){auto& value=replacement.hyperSettings;
            ar.Pod(value.values);ar.Pod(value.opaqueSelectors);ar.Pod(value.secondary);ar.Pod(value.extra);ar.Pod(value.versus);ar.Pod(replacement.hyperSettingsReady);
        }else{
            replacement.options(replacement.settings);
            replacement.hyperSettingsReady=replacement.board->Read8(0xff8099)==1;
            if(replacement.hyperSettingsReady){auto& value=replacement.hyperSettings;auto& machine=*replacement.board;
                for(unsigned i=0;i<5;++i)value.values[i]=machine.Read8(HyperOptions::addresses[i]);
                value.opaqueSelectors={machine.Read8(0xff80de),machine.Read8(0xff80a5)};
                for(unsigned i=0;i<3;++i)value.extra[i]=machine.Read8((0xff43bau+i)^1u);
                for(unsigned i=0;i<8;++i)value.secret[i]=machine.Read8((0xff4372u+i)^1u);
                for(unsigned i=0;i<32;++i)value.playerSecret[i]=machine.Read8((0xff437cu+i)^1u);
                value.playerMasks={machine.Read16(0xff43b0),machine.Read16(0xff43b2)};
                value.secretMode=machine.Read8(0xff43b5);value.versus={machine.Read8(0xff4311),machine.Read8(0xff4310)};
                if(value.valid())replacement.hyperOptions(value);
            }
        }
    }
    if(assets->upper){
        if(version==15){ar.Pod(replacement.upperSettings.values);ar.Pod(replacement.upperSettings.extra);ar.Pod(replacement.upperSettings.versus);ar.Pod(replacement.upperSettings.secondary);ar.Pod(replacement.upperRecordsReady);}
        else{
            replacement.options(replacement.settings);
            replacement.upperRecordsReady=replacement.board->Read8(0xff8099)==1;
            if(replacement.upperRecordsReady){
                for(unsigned i=0;i<3;++i)replacement.upperSettings.extra[i]=replacement.board->Read8((0xff43a7u+i)^1u);
                for(unsigned i=0;i<8;++i)replacement.upperSettings.secret[i]=replacement.board->Read8((0xff4372u+i)^1u);
            }
        }
    }
    if(assets->isAlpha3()){
        if(version==14){ar.Pod(replacement.alpha3Settings.values);ar.Pod(replacement.alpha3Settings.extra);ar.Pod(replacement.alpha3Settings.versus);ar.Pod(replacement.alpha3Settings.secondary);ar.Pod(replacement.alpha3RecordsReady);}
        else{
            replacement.options(replacement.settings);
            replacement.alpha3RecordsReady=replacement.board->Read8(0xff8099)==1;
            if(replacement.alpha3RecordsReady){
                for(unsigned i=0;i<3;++i)replacement.alpha3Settings.extra[i]=replacement.board->Read8((0xff41a5u+i)^1u);
                for(unsigned i=0;i<8;++i)replacement.alpha3Settings.secret[i]=replacement.board->Read8((0xff4172u+i)^1u);
            }
        }
    }
    if(assets->gold&&get32(incoming.data()+8)>=4){ar.Pod(replacement.goldSettings.values);ar.Pod(replacement.goldSettings.extra);ar.Pod(replacement.goldRecordsReady);}
    else if(assets->gold)replacement.goldRecordsReady=replacement.board->Read8(0xFF8099)==1;
    if(assets->gold&&get32(incoming.data()+8)>=5)ar.Pod(replacement.goldSettings.versus);
    if(assets->alpha2&&get32(incoming.data()+8)>=7){ar.Pod(replacement.alpha2Settings.values);ar.Pod(replacement.alpha2Settings.extra);ar.Pod(replacement.alpha2Settings.versus);ar.Pod(replacement.alpha2RecordsReady);}
    else if(assets->alpha2)replacement.alpha2RecordsReady=replacement.board->Read8(0xff8099)==1;
    if(assets->zero2alpha&&version==12){ar.Pod(replacement.zero2alphaSettings.values);ar.Pod(replacement.zero2alphaSettings.extra);ar.Pod(replacement.zero2alphaSettings.versus);ar.Pod(replacement.zero2alphaRecordsReady);}
    else if(assets->zero2alpha)replacement.zero2alphaRecordsReady=replacement.board->Read8(0xff8099)==1;
    if(assets->alpha1&&version==13){ar.Pod(replacement.alphaSettings.values);ar.Pod(replacement.alphaSettings.extra);ar.Pod(replacement.alphaSettings.versus);ar.Pod(replacement.alphaRecordsReady);}
    else if(assets->alpha1)replacement.alphaRecordsReady=replacement.board->Read8(0xff8199)==1;
    if(get32(incoming.data()+8)>=6)ar.Pod(replacement.wideArena);
    if(assets->gemfighter&&version>=17){
        ar.Vec(replacement.gemfighterPaletteData);ar.Check(replacement.gemfighterPaletteData.empty()||replacement.gemfighterPaletteData.size()==7680);
        if(ar.Ok()&&!replacement.gemfighterPaletteData.empty())replacement.gemfighterPalettes(replacement.gemfighterPaletteData);
        uint8_t request=0,exit=0;ar.Pod(request);ar.Pod(exit);ar.Check(request<=1&&exit<=1);
        replacement.originalOptionRequested=request;replacement.originalOptionExit=exit;ar.Pod(replacement.gemfighterSettings.secret);
        if(version==18)replacement.resources->SerializeGemFighterVideo(ar);
    }
    if(assets->hyper&&version==16){
        ar.Vec(replacement.hyperPaletteData);ar.Check(replacement.hyperPaletteData.empty()||replacement.hyperPaletteData.size()==0x11800);
        if(ar.Ok()&&!replacement.hyperPaletteData.empty())replacement.hyperPalettes(replacement.hyperPaletteData);
        uint8_t request=0,exit=0;ar.Pod(request);ar.Pod(exit);ar.Check(request<=1&&exit<=1);
        replacement.originalOptionRequested=request;replacement.originalOptionExit=exit;auto& value=replacement.hyperSettings;
        ar.Pod(value.secret);ar.Pod(value.playerSecret);ar.Pod(value.playerMasks);ar.Pod(value.secretMode);
        if(ar.Ok()&&value.valid()){
            const auto legacyValues=replacement.settings.values;replacement.hyperOptions(value);
            ar.Check(replacement.settings.values==legacyValues);
        }
    }
    if(assets->upper&&version==15){
        ar.Vec(replacement.upperPaletteData);ar.Check(replacement.upperPaletteData.empty()||replacement.upperPaletteData.size()==0x8750);
        if(ar.Ok()&&!replacement.upperPaletteData.empty())replacement.upperPalettes(replacement.upperPaletteData);
        uint8_t request=0,exit=0;ar.Pod(request);ar.Pod(exit);ar.Check(request<=1&&exit<=1);
        replacement.originalOptionRequested=request;replacement.originalOptionExit=exit;ar.Pod(replacement.upperSettings.secret);
        if(ar.Ok()&&replacement.upperSettings.valid()){
            // Keep legacy Home-overlay values consistent without losing opaque
            // native flags or rawF63. No preference IO occurs during state load.
            const auto legacyValues=replacement.settings.values;
            replacement.upperOptions(replacement.upperSettings);
            ar.Check(replacement.settings.values==legacyValues);
        }
    }
    if(assets->isAlpha3()&&version==14){
        ar.Vec(replacement.alpha3PaletteData);ar.Check(replacement.alpha3PaletteData.empty()||replacement.alpha3PaletteData.size()==0x6940);
        if(ar.Ok()&&!replacement.alpha3PaletteData.empty())replacement.alpha3Palettes(replacement.alpha3PaletteData);
        uint8_t request=0,exit=0;ar.Pod(request);ar.Pod(exit);ar.Check(request<=1&&exit<=1);
        replacement.originalOptionRequested=request;replacement.originalOptionExit=exit;ar.Pod(replacement.alpha3Settings.secret);
        if(ar.Ok()&&replacement.alpha3Settings.valid()){
            // Keep legacy Home-overlay values consistent without losing opaque
            // native flags or raw343. No preference IO occurs during state load.
            const auto legacyValues=replacement.settings.values;
            replacement.alpha3Options(replacement.alpha3Settings);
            ar.Check(replacement.settings.values==legacyValues);
        }
    }
    if(assets->gold&&get32(incoming.data()+8)>=8){
        ar.Vec(replacement.goldPaletteData);
        ar.Check(replacement.goldPaletteData.empty()||replacement.goldPaletteData.size()==31*960);
        if(ar.Ok()&&!replacement.goldPaletteData.empty())replacement.board->SetProgramData(0x2027d0,replacement.goldPaletteData);
    }
    if(assets->gold&&get32(incoming.data()+8)>=9){
        uint8_t request=0,exit=0;ar.Pod(request);ar.Pod(exit);ar.Check(request<=1&&exit<=1);
        replacement.originalOptionRequested=request;replacement.originalOptionExit=exit;
    }
    if(assets->gold){
        if(get32(incoming.data()+8)>=10){ar.Pod(replacement.goldSettings.secret);ar.Pod(replacement.goldSettings.nativeExtraTail);}
        else{
            for(unsigned i=0;i<replacement.goldSettings.secret.size();++i)
                replacement.goldSettings.secret[i]=replacement.board->Read8((0xff5732u+i)^1u);
            replacement.goldSettings.nativeExtraTail=replacement.board->Read8(0xff5756);
        }
    }
    if(assets->alpha2){
        if(version==11){
            ar.Vec(replacement.alpha2PaletteData);
            ar.Check(replacement.alpha2PaletteData.empty()||replacement.alpha2PaletteData.size()==24*960);
            if(ar.Ok()&&!replacement.alpha2PaletteData.empty())replacement.board->SetProgramData(0x1ca740,replacement.alpha2PaletteData);
            uint8_t request=0,exit=0;ar.Pod(request);ar.Pod(exit);ar.Check(request<=1&&exit<=1);
            replacement.originalOptionRequested=request;replacement.originalOptionExit=exit;
            ar.Pod(replacement.alpha2Settings.secret);
        }else for(unsigned i=0;i<replacement.alpha2Settings.secret.size();++i)
            replacement.alpha2Settings.secret[i]=replacement.board->Read8((0xff5732u+i)^1u);
    }
    if(assets->zero2alpha){
        if(version==12){
            ar.Vec(replacement.zero2alphaPaletteData);
            ar.Check(replacement.zero2alphaPaletteData.empty()||replacement.zero2alphaPaletteData.size()==30*960);
            if(ar.Ok()&&!replacement.zero2alphaPaletteData.empty())replacement.board->SetProgramData(0x1f6290,replacement.zero2alphaPaletteData);
            uint8_t request=0,exit=0;ar.Pod(request);ar.Pod(exit);ar.Check(request<=1&&exit<=1);
            replacement.originalOptionRequested=request;replacement.originalOptionExit=exit;ar.Pod(replacement.zero2alphaSettings.secret);
        }else for(unsigned i=0;i<replacement.zero2alphaSettings.secret.size();++i)
            replacement.zero2alphaSettings.secret[i]=replacement.board->Read8((0xff5732u+i)^1u);
    }
    if(assets->alpha1){
        if(version==13){
            ar.Vec(replacement.alphaPaletteData);
            ar.Check(replacement.alphaPaletteData.empty()||replacement.alphaPaletteData.size()==13*1024);
            if(ar.Ok()&&!replacement.alphaPaletteData.empty())replacement.board->SetProgramData(0xfcd10,replacement.alphaPaletteData);
            uint8_t request=0,exit=0;ar.Pod(request);ar.Pod(exit);ar.Check(request<=1&&exit<=1);
            replacement.originalOptionRequested=request;replacement.originalOptionExit=exit;
            ar.Pod(replacement.alphaSettings.secret);ar.Pod(replacement.alphaSettings.bgmVersion);
        }else if(replacement.alphaRecordsReady){
            for(unsigned i=0;i<replacement.alphaSettings.values.size();++i){
                auto value=replacement.board->Read8(AlphaOptions::addresses[i]);
                if(i==4){ar.Check(value>=1);if(value)--value;}
                replacement.alphaSettings.values[i]=value;
            }
            for(unsigned i=0;i<3;++i)replacement.alphaSettings.extra[i]=replacement.board->Read8((0xff4952u+i)^1u);
            for(unsigned i=0;i<8;++i)replacement.alphaSettings.secret[i]=replacement.board->Read8((0xff4932u+i)^1u);
            replacement.alphaSettings.versus={replacement.board->Read8(0xff48e1),replacement.board->Read8(0xff48e0)};
            replacement.alphaSettings.bgmVersion=replacement.board->Read8(0xff81cf);
        }
    }
    if (!ar.Ok() || !ar.AtEnd() || replacement.board->ram.size()!=0x10000 ||
        replacement.board->videoRam.size()!=0x30000 || replacement.board->objectRam.size()!=0x4000 ||
        replacement.board->extraRam.size()!=(assets->mix?0x4002u:0x4000u) || !replacement.settings.valid() || !replacement.gemfighterSettings.valid() || !replacement.hyperSettings.valid() || !replacement.upperSettings.valid() || !replacement.alpha3Settings.valid() || !replacement.goldSettings.valid() || !replacement.alpha2Settings.valid() || !replacement.zero2alphaSettings.valid() || !replacement.alphaSettings.valid() || replacement.gemfighterRecordsReady>1 || replacement.hyperSettingsReady>1 || replacement.upperRecordsReady>1 || replacement.alpha3RecordsReady>1 || replacement.alphaRecordsReady>1 || replacement.alpha2RecordsReady>1 || replacement.zero2alphaRecordsReady>1 || replacement.goldRecordsReady>1 || replacement.wideArena>1) throw std::runtime_error("Invalid save-state layout");
    board.swap(replacement.board); resources.swap(replacement.resources);
    settings=replacement.settings;
    gemfighterSettings=replacement.gemfighterSettings;gemfighterPaletteData.swap(replacement.gemfighterPaletteData);gemfighterRecordsReady=replacement.gemfighterRecordsReady;
    hyperSettings=replacement.hyperSettings;hyperPaletteData.swap(replacement.hyperPaletteData);hyperSettingsReady=replacement.hyperSettingsReady;
    upperSettings=replacement.upperSettings;upperPaletteData.swap(replacement.upperPaletteData);upperRecordsReady=replacement.upperRecordsReady;
    alpha3Settings=replacement.alpha3Settings;alpha3PaletteData.swap(replacement.alpha3PaletteData);alpha3RecordsReady=replacement.alpha3RecordsReady;
    alphaSettings=replacement.alphaSettings;alphaPaletteData.swap(replacement.alphaPaletteData);alphaRecordsReady=replacement.alphaRecordsReady;
    goldSettings=replacement.goldSettings;goldPaletteData.swap(replacement.goldPaletteData);goldRecordsReady=replacement.goldRecordsReady;alpha2Settings=replacement.alpha2Settings;alpha2PaletteData.swap(replacement.alpha2PaletteData);alpha2RecordsReady=replacement.alpha2RecordsReady;zero2alphaSettings=replacement.zero2alphaSettings;zero2alphaPaletteData.swap(replacement.zero2alphaPaletteData);zero2alphaRecordsReady=replacement.zero2alphaRecordsReady;wideArena=replacement.wideArena;
    originalOptionRequested=replacement.originalOptionRequested;originalOptionExit=replacement.originalOptionExit;bindServices();
}
}
