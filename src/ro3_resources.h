// Anthology Alpha 3 resource mapping. Layout facts: pinned HSFA's MIT-licensed
// banc_sprites.lua / banc_plans.lua. Board execution: cps2recomp (GPL-3.0-only).
#pragma once
#include "../third_party/cps2recomp/machine/machine.h"
#include "../third_party/cps2recomp/runtime/state.h"
#include <array>
#include <filesystem>
#include <map>
#include <memory>

namespace alpha {
class HyperAudio;
struct ResourceProfile {
    uint32_t animationPointer=0xFF3E48;
    int commonBank=254, defaultAnimation=456;
    bool directPlanes=false;
    bool fixedGoldBanks=false;
    bool nativeAnthologyAudio=false;
    bool flatObjects=false;
    uint32_t portBase=0xF00000,portBytes=0xB0000;
    std::array<uint32_t,3> planeBases={0x3000000,0x3400000,0x3A00000};
    bool directPalette=false;
    uint16_t characterByte=0x103;
    int auxiliaryBank=0;
    bool alpha2Banks=false;
    std::array<int,8> staticObjectBanks={};
    bool graftPlaneSwitches = false;
    bool wrapUnflippedObjects = false;
    uint32_t videoPageSelectors = 0;
    bool restoreGemVersusMusic = false;
    static ResourceProfile HyperMax() {
        auto p = Hyper();
        p.graftPlaneSwitches = true;
        return p;
    }
    static ResourceProfile Upper() { return {0xFF40BC,351,455,true}; }
    static ResourceProfile Gold() { return {0,527,0,true,true}; }
    static ResourceProfile Hyper() { return {0xFF40BC,545,0,true,false,true}; }
    static ResourceProfile Alpha() {
        ResourceProfile p;
        p.animationPointer=0;p.commonBank=207;p.defaultAnimation=0;
        p.directPlanes=true;p.flatObjects=true;
        p.portBase=0xE00000;p.portBytes=0x130000;
        p.planeBases={0x1000000,0x800000,0x800000};
        p.directPalette=true;
        return p;
    }
    static ResourceProfile Alpha2() {
        ResourceProfile p;
        p.animationPointer=0;p.commonBank=225;p.defaultAnimation=249;
        p.directPlanes=true;p.directPalette=true;p.characterByte=0x83;p.auxiliaryBank=228;
        p.alpha2Banks=true;
        // The original e227 store supplies both 16x16 and 32x32 scroll tiles.
        p.planeBases[2]=p.planeBases[1];
        p.portBase=0xE00000;p.portBytes=0x130000;
        return p;
    }
    static ResourceProfile GemFighter() {
        ResourceProfile p;
        p.animationPointer=0;p.commonBank=537;p.defaultAnimation=0;
        p.directPlanes=true;p.directPalette=true;
        p.portBase=0xE00000;p.portBytes=0x130000;
        p.planeBases={0x1000000,0x1800000,0x2000000};
        p.staticObjectBanks={537,538,539,0,0,0,0,0};
        p.wrapUnflippedObjects=true;
        p.videoPageSelectors=0xff801c;
        p.restoreGemVersusMusic=true;
        return p;
    }
};
class Ro3Resources {
public:
    Ro3Resources(cps2recomp::Machine &machine, const std::filesystem::path &tables, ResourceProfile profile={},
                 const std::filesystem::path &audio={}, std::span<const uint8_t> maxVoices={});
    ~Ro3Resources();
    void Serialize(cps2recomp::Archive &ar,bool includePortRam=true);
    void SerializeGemFighterVideo(cps2recomp::Archive &ar);
    void AudioFrame();
    void AudioCommand();
    uint16_t PlaneCodeForRender(unsigned plane,uint16_t local) const { return ConvertPlane(plane,local); }
    uint64_t lists = 0, tiles = 0, missing = 0, truncated = 0;
private:
    cps2recomp::Machine &m;
    const ResourceProfile profile;
    std::unique_ptr<HyperAudio> hyperAudio;
    std::map<std::string, std::vector<uint32_t>> banks;
    std::array<int, 256> characters;
    std::map<uint32_t, int> animations;
    std::vector<uint16_t> objects = std::vector<uint16_t>(0x8000);
    std::vector<int64_t> ages = std::vector<int64_t>(0x8000, -10000);
    std::vector<uint16_t> rawVideo = std::vector<uint16_t>(0x18000);
    std::vector<uint8_t> rawValid = std::vector<uint8_t>(0x18000);
    // Each recovery profile reserves its own private range. Sound is separate.
    std::vector<uint8_t> portRam;
    std::array<uint32_t, 3> bases = {};
    int animationBank = 456;
    std::array<uint16_t, 3> graftPlaneRegisters = {};
    uint16_t queuedGemScrollPage = 0;
    bool Write(uint32_t at, uint16_t value, uint16_t mask);
    bool Read(uint32_t at,uint16_t &value);
    void Publish(uint32_t page, uint32_t end);
    uint16_t ConvertPlane(unsigned plane, uint16_t local) const;
    void SetPlane(unsigned plane, uint16_t value);
    const std::vector<uint32_t> *Bank(const std::string &name) const;
};
}
