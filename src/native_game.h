// Native Alpha 3 game boundary for the approved HostKit.
#pragma once
#include "ro3_resources.h"
#include "game_options.h"
#include "../third_party/RecompHostKit/include/recomp_hostkit/game.hpp"
#include <array>
#include <memory>
#include <utility>

namespace alpha {
struct Assets {
    cps2recomp::RomSet rom, external;
    std::filesystem::path tables;
    std::array<uint8_t, 32> identity;
    std::filesystem::path hyperAudioDirectory;
    std::vector<uint8_t> hyperMaxVoices;
    std::array<uint16_t, 3> transparentTiles{};
    bool upper=false,gold=false,hyper=false,hyperMax=false,alpha1=false,alpha2=false,zero2alpha=false,gemfighter=false,mix=false;
    bool isAlpha3()const{return !upper&&!gold&&!hyper&&!alpha1&&!alpha2&&!zero2alpha&&!gemfighter&&!mix;}
    const char *key() const {return mix?"sfz3mix":gemfighter?"gemfighter":alpha1?"alpha":alpha2?"alpha2":zero2alpha?"zero2alpha":hyperMax?"hyper-max":hyper?"hyper":gold?"alpha2gold":upper?"upper":"alpha3";}
    const char *title() const {return mix?"STREET FIGHTER ZERO 3 MIX":gemfighter?"SUPER GEM FIGHTER MINI MIX":alpha1?"STREET FIGHTER ALPHA":alpha2?"STREET FIGHTER ALPHA 2":zero2alpha?"STREET FIGHTER ZERO 2 ALPHA":hyperMax?"HYPER STREET FIGHTER ALPHA MAX":hyper?"HYPER STREET FIGHTER ALPHA":gold?"ALPHA 2 GOLD":upper?"ALPHA 3 UPPER":"ALPHA 3";}
    bool hasOptionOverlay() const {return !gemfighter&&!alpha1&&!zero2alpha&&!mix;}
    bool hasRecordOverlay() const {return (hasOptionOverlay()||zero2alpha||alpha1||gemfighter)&&!hyper;}
    bool compactRecords()const{return gold||alpha2||zero2alpha;}
    bool hasNativeOptions()const{return gemfighter||hyper||upper||gold||alpha2||zero2alpha||alpha1||isAlpha3();}
    bool hasArenaHooks() const {return !gemfighter&&!mix;}
    bool alpha2Family() const {return gold||alpha2||zero2alpha;}
    bool alpha2Audio() const {return alpha2Family();}
    bool hasExtraProgram() const {return !gemfighter&&!alpha1&&!alpha2&&!zero2alpha&&!mix;}
    uint32_t modeCursor() const {return mix?0:gemfighter?0xFF5331:alpha1?0xFF4801:alpha2||zero2alpha||gold?0xFF5601:upper||hyper?0xFF4201:0xFF4001;}
    uint32_t externalBase() const {return hyperMax?0x410000:hyper?0x940000:0xA00000;}
    explicit Assets(const std::filesystem::path &directory);
    bool matchesSavedIdentity(std::span<const uint8_t, 32> saved) const;
private:
    std::array<uint8_t, 32> readIdentity(std::span<const uint8_t> extension, bool useMusicIndex) const;
};
class NativeGame final : public rhk::net::Game {
    std::shared_ptr<const Assets> assets;
    std::unique_ptr<cps2recomp::Machine> board;
    std::unique_ptr<Ro3Resources> resources;
    GameOptions settings;
    GemFighterOptions gemfighterSettings;
    std::vector<uint8_t> gemfighterPaletteData;
    uint8_t gemfighterRecordsReady=0;
    HyperOptions hyperSettings;
    std::vector<uint8_t> hyperPaletteData;
    uint8_t hyperSettingsReady=0;
    UpperOptions upperSettings;
    std::vector<uint8_t> upperPaletteData;
    uint8_t upperRecordsReady=0;
    Alpha3Options alpha3Settings;
    std::vector<uint8_t> alpha3PaletteData;
    uint8_t alpha3RecordsReady=0;
    AlphaOptions alphaSettings;
    std::vector<uint8_t> alphaPaletteData;
    uint8_t alphaRecordsReady=0;
    GoldOptions goldSettings;
    std::vector<uint8_t> goldPaletteData;
    Alpha2Options alpha2Settings;
    std::vector<uint8_t> alpha2PaletteData;
    uint8_t alpha2RecordsReady=0;
    Zero2AlphaOptions zero2alphaSettings;
    std::vector<uint8_t> zero2alphaPaletteData;
    uint8_t zero2alphaRecordsReady=0;
    uint8_t goldRecordsReady=0;
    uint8_t wideArena=0;
    bool originalOptionRequested=false,originalOptionExit=false;
    std::vector<uint8_t> serviceMap;
    void bindServices();
    void create();
public:
    explicit NativeGame(std::shared_ptr<const Assets>);
    void reset(uint64_t seed) override;
    void select(std::shared_ptr<const Assets>);
    rhk::net::Bytes save() const override;
    void load(std::span<const uint8_t>) override;
    rhk::net::Output step(rhk::net::Pads) override;
    const GameOptions &options() const {return settings;}
    void options(const GameOptions &value);
    const GemFighterOptions& gemfighterOptions()const{return gemfighterSettings;}
    void gemfighterOptions(const GemFighterOptions&);
    void gemfighterPalettes(const std::vector<uint8_t>&);
    const HyperOptions& hyperOptions()const{return hyperSettings;}
    void hyperOptions(const HyperOptions&);
    void hyperPalettes(const std::vector<uint8_t>&);
    const UpperOptions& upperOptions()const{return upperSettings;}
    void upperOptions(const UpperOptions&);
    void upperPalettes(const std::vector<uint8_t>&);
    const Alpha3Options& alpha3Options()const{return alpha3Settings;}
    void alpha3Options(const Alpha3Options&);
    void alpha3Palettes(const std::vector<uint8_t>&);
    const AlphaOptions& alphaOptions()const{return alphaSettings;}
    void alphaOptions(const AlphaOptions&);
    void alphaPalettes(const std::vector<uint8_t>&);
    const GoldOptions &goldOptions() const {return goldSettings;}
    void goldOptions(const GoldOptions &value);
    void goldPalettes(const std::vector<uint8_t>&);
    const Alpha2Options &alpha2Options()const{return alpha2Settings;}
    void alpha2Options(const Alpha2Options &value);
    void alpha2Palettes(const std::vector<uint8_t>&);
    const Zero2AlphaOptions& zero2alphaOptions()const{return zero2alphaSettings;}
    void zero2alphaOptions(const Zero2AlphaOptions&);
    void zero2alphaPalettes(const std::vector<uint8_t>&);
    bool wideGameplay() const {return wideArena!=0;}
    void wideGameplay(bool value) {wideArena=value;}
    bool recordsReady();
    bool takeOriginalOptionRequest() { return std::exchange(originalOptionRequested, false); }
    void finishOriginalOptions() { originalOptionExit=!assets->hyperMax; }
    bool previewRequest(std::span<const uint8_t>);
    void previewAudioFrame();
    cps2recomp::Machine &machine() { return *board; }
    const cps2recomp::Machine &machine() const { return *board; }
    const Assets &data() const { return *assets; }
    const Ro3Resources &resourceMap() const { return *resources; }
};
}
