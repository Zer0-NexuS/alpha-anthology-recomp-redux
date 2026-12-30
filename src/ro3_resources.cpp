#include "ro3_resources.h"
#include "gemfighter_widescreen.h"
#include "hyper_audio.h"
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace alpha {
namespace {
uint16_t word(const uint8_t *p) { return (p[0] << 8) | p[1]; }
void put(uint8_t *p, uint16_t v) { p[0] = v >> 8; p[1] = v; }
uint16_t combine(uint16_t old, uint16_t value, uint16_t mask) { return (old & ~mask) | (value & mask); }

uint16_t gemVideoBank(uint16_t selector) {
    return selector >= 0x6800 && selector < 0x6c00 ? selector + 0x2800 : 0;
}

bool gemStageUsesPagedScroll(const cps2recomp::Machine &machine) {
    return gemfighter::StagePicture(machine) && gemfighter::ScrollOnePageOrigin(gemfighter::Stage(machine));
}

bool gemStageScrollPage(uint16_t bank) {
    return bank == gemfighter::firstScrollPage || bank == gemfighter::secondScrollPage;
}

// Ingrid's MAX selection preview merges the two PSP layers into 15 opaque pens.
// The six matching palettes follow the original costume order in select_u.pac.
constexpr std::array<uint16_t, 15> ingridPreviewColours[] = {
    {0xfff, 0xbbd, 0x88b, 0x66a, 0xfb8, 0xa53, 0xf93, 0xf72, 0xc40, 0x610, 0xd90, 0x421, 0x332, 0x221, 0x111},
    {0xfff, 0xbbd, 0x88b, 0x66a, 0xfb8, 0xa53, 0x15c, 0x14a, 0x137, 0x015, 0xd90, 0x421, 0x332, 0x221, 0x111},
    {0xfff, 0xddd, 0xbbb, 0x888, 0xfb8, 0xa53, 0xaae, 0x98e, 0x65b, 0x336, 0xd90, 0x211, 0x422, 0x311, 0x211},
    {0xfff, 0xddd, 0xbbb, 0x888, 0xfb8, 0xa53, 0x7b5, 0x4a3, 0x262, 0x030, 0xd90, 0x211, 0x422, 0x311, 0x211},
    {0xfff, 0xbbd, 0x88b, 0x66a, 0xfb8, 0x953, 0x333, 0x222, 0x111, 0x000, 0xd90, 0x111, 0xdde, 0xbbd, 0x88b},
    {0xfff, 0xbbd, 0x88b, 0x66a, 0xfb8, 0x953, 0xf6b, 0xf49, 0xc27, 0x715, 0xd90, 0x111, 0xdde, 0xbbd, 0x88b},
};

void DrawIngridPreviewPalette(cps2recomp::Machine &machine) {
    if(machine.Read16(0xff8000)!=2||machine.Read16(0xff8004)!=2||machine.Read16(0xff8008)!=4)return;
    constexpr unsigned ingrid = 0x2e;
    const std::array fighter{machine.Read8(0xff8503),machine.Read8(0xff8903)};
    if(fighter[0]!=ingrid&&fighter[1]!=ingrid)return;
    const auto upload=machine.video.DecodePalette();
    if(!(upload.pages&1))return;
    constexpr uint16_t bodyInk[] = {0xf93, 0x15c, 0xaae, 0x7b5, 0x333, 0xf6b};
    for(unsigned side=0;side<fighter.size();++side){
        if(fighter[side]!=ingrid)continue;
        const unsigned slot=8+side;
        const auto *source=upload.colours[0]+slot*16;
        // The unused pen carries the PSP palette number. Each costume is a
        // group of eight, and the preview loader reads its first body palette.
        const unsigned number=source[15]&0xfff;
        const unsigned costume=number/8;
        if(number%8||costume>=std::size(ingridPreviewColours)||(source[8]&0xfff)!=bodyInk[costume])continue;
        auto colours=ingridPreviewColours[costume];
        for(size_t i=0;i<colours.size();++i)colours[i]|=source[i]&0xf000;
        machine.video.SetObjectPalette(slot,colours);
    }
}
}

Ro3Resources::Ro3Resources(cps2recomp::Machine &machine, const std::filesystem::path &tables, ResourceProfile value,
                           const std::filesystem::path &audio, std::span<const uint8_t> maxVoices) : m(machine),profile(value) {
    if((profile.portBase&1)||(profile.portBytes&1)||profile.portBytes<2||
       uint64_t(profile.portBase)+profile.portBytes>0xFF0000)
        throw std::runtime_error("Invalid native private-memory reservation");
    portRam.resize(profile.portBytes);
    if(profile.nativeAnthologyAudio){
        const auto directory=audio.empty()?tables.parent_path()/"audio":audio;
        if(std::filesystem::is_directory(directory))
            hyperAudio=std::make_unique<HyperAudio>(m,directory,maxVoices);
        m.nativeAudioDevice=true;
    }
    animationBank=profile.defaultAnimation;
    characters.fill(-1);
    for (auto &entry : std::filesystem::directory_iterator(tables)) {
        if (entry.path().extension() != ".bin") continue;
        std::ifstream f(entry.path(), std::ios::binary | std::ios::ate);
        const auto bytes = f.tellg();
        if (bytes < 0 || bytes % 4) throw std::runtime_error("Invalid bank table");
        f.seekg(0);
        auto &out = banks[entry.path().stem().string()];
        for (std::streamoff n = 0; n < bytes; n += 4) {
            uint8_t p[4]; f.read(reinterpret_cast<char *>(p), 4);
            out.push_back(uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24));
        }
        if (!f) throw std::runtime_error("Incomplete bank table");
    }
    std::ifstream file(tables / "carte.txt");
    if (!file) throw std::runtime_error("Missing bank map");
    std::string line, kind;
    while (std::getline(file, line)) {
        std::istringstream row(line);
        uint32_t key; int index;
        if (row >> kind >> key >> index) {
            if (kind == "perso" && key < 256) characters[key] = index;
            if (kind == "anim") animations[key] = index;
        }
    }
    m.video.anthology = true;
    m.video.anthologyMontageLighting = profile.alpha2Banks || profile.fixedGoldBanks;
    if (profile.directPlanes) {
        m.video.anthologyPlaneBases = profile.planeBases;
        for (size_t i = 0; i < graftPlaneRegisters.size(); ++i)
            graftPlaneRegisters[i] = uint16_t(profile.planeBases[i] >> 16);
    }
    m.resourceWrite = [this](uint32_t at, uint16_t value, uint16_t mask) { return Write(at, value, mask); };
    m.resourceRead = [this](uint32_t at,uint16_t &value){return Read(at,value);};
    if (profile.directPalette || profile.graftPlaneSwitches) m.resourceVideoBegin = [this] {
        if (profile.graftPlaneSwitches) {
            // The results table uses HYPER plane codes once its stage fade
            // ends. A match on an Upper stage leaves different bases latched.
            const bool results = m.Read16(0xFF8000) == 2 && m.Read16(0xFF8004) == 0xE &&
                                 m.Read16(0xFF8008) >= 4;
            for (size_t i = 0; i < graftPlaneRegisters.size(); ++i)
                m.video.anthologyPlaneBases[i] = results ? profile.planeBases[i]
                                                       : uint32_t(graftPlaneRegisters[i] & 0x07ff) << 16;
            DrawIngridPreviewPalette(m);
        }
        if (profile.directPalette) {
            if (profile.videoPageSelectors) {
                // Gem Fighter's three scroll maps, row table and CLUT are selected
                // in work RAM. Recovery relocated these pages from 680000 to 900000.
                const bool wasFinish = m.cpsA[3] == 0x9240;
                const bool paged = gemStageUsesPagedScroll(m);
                const unsigned firstLivePage = paged && m.cpsA[1] != 0x9200 ? 1 : 0;
                for (unsigned page = firstLivePage; page < 5; ++page) {
                    const auto bank = gemVideoBank(m.Read16(profile.videoPageSelectors + 2 * page));
                    if (bank) m.cpsA[page + 1] = bank;
                }
                // Gem's finish routine at 0x8836 overrides the normal map
                // selectors in D3/D2 without storing them in the stage table.
                const bool fight = gemfighter::StagePicture(m);
                const bool request = m.ram[0x81a4] && m.Read16(0xff803e) == 0x1111 &&
                                     (m.Read16(0xff8036) & 0x3fc0) == 0x3600;
                const bool finish = fight && m.objectRegs[2] == 0x1111 && (request || wasFinish);
                if (finish) {
                    m.cpsA[1] = gemVideoBank(0x6a00);
                    m.cpsA[3] = gemVideoBank(0x6a40);
                }
                // Priority arrives one field ahead of the scrolls. At either
                // boundary pair it with the queued coordinates from 0x1556.
                if (fight && finish != wasFinish) {
                    for (unsigned i : {6u, 7u, 10u, 11u})
                        m.cpsA[i] = m.Read16(0xff804e + (i - 6) * 2);
                }
            }
            m.video.CopyPalette();
            if (m.nativeVideo.Active()) m.nativeVideo.BoardPalette(m.video.DecodePalette());
        }
    };
}
Ro3Resources::~Ro3Resources() { m.resourceWrite = {};m.resourceRead={};m.resourceVideoBegin={}; }
bool Ro3Resources::Read(uint32_t at,uint16_t &value){
    if (profile.graftPlaneSwitches && at >= 0x804200 && at < 0x804206) {
        value = graftPlaneRegisters[(at - 0x804200) / 2];
        return true;
    }
    if(at<profile.portBase||at-profile.portBase>profile.portBytes-2)return false;
    value=word(portRam.data()+at-profile.portBase);return true;
}
const std::vector<uint32_t> *Ro3Resources::Bank(const std::string &name) const {
    auto found = banks.find(name); return found == banks.end() ? nullptr : &found->second;
}
uint16_t Ro3Resources::ConvertPlane(unsigned plane, uint16_t local) const {
    if(profile.directPlanes)return local;
    static const char *names[] = {"plan1", "plan2", "f312"};
    static const uint32_t subtract[] = {0x20000, 0x10000, 0x4000};
    static const uint16_t fallback[] = {0, 0x5600, 0x0B00};
    auto table = Bank(names[plane]);
    if (table && local < table->size()) {
        uint32_t code = (*table)[local];
        if (code != 0xFFFFFFFF && code >= subtract[plane] && code - subtract[plane] <= 0xFFFF)
            return code - subtract[plane];
    }
    return local + fallback[plane];
}
void Ro3Resources::SetPlane(unsigned plane, uint16_t value) {
    const uint32_t base = uint32_t(value & 0xFFC0) << 8;
    if (bases[plane] == base) return;
    bases[plane] = base;
    if (base < 0x900000 || base + 0x4000 > 0x930000) return;
    for (uint32_t at = base; at < base + 0x4000; at += 4) {
        const uint32_t i = (at - 0x900000) / 2;
        uint8_t *p = m.videoRam.data() + at - 0x900000;
        if (!rawValid[i]) { rawVideo[i] = word(p); rawValid[i] = 1; }
        put(p, ConvertPlane(plane, rawVideo[i]));
    }
}
bool Ro3Resources::Write(uint32_t at, uint16_t value, uint16_t mask) {
    if (at == 0x80410c && profile.videoPageSelectors && m.cpu.pc == 0x1556) {
        // The native scroll routine uploads its previously queued X before
        // staging the next X. Carry the selected tile map through the same
        // delay. During battle the live selector can reset briefly as the
        // stage logic computes the next pair.
        const auto next = gemVideoBank(m.Read16(profile.videoPageSelectors));
        if (gemStageUsesPagedScroll(m)) {
            if (queuedGemScrollPage) {
                m.cpsA[1] = queuedGemScrollPage;
            } else {
                // Old snapshots did not carry the queued page. Recover it
                // from the two staged X words and the original page origins.
                const int stage = gemfighter::Stage(m);
                const int camera = int16_t(m.Read16(0xff8052)) + cps2recomp::Video::kFirstColumn;
                const int expected = stage == 2 ? 48 + camera / 2 + (camera / 2) / 4 : camera;
                const int local = int16_t(value) + cps2recomp::Video::kFirstColumn;
                m.cpsA[1] = expected - local > gemfighter::ScrollOnePageOrigin(stage) / 2
                    ? gemfighter::secondScrollPage : gemfighter::firstScrollPage;
            }
        }
        queuedGemScrollPage = gemStageScrollPage(next) ? next : 0;
    }
    if(at==0x61801E&&(mask&0x00FF)&&(value&0xFF)!=0xFF){
        if(profile.nativeAnthologyAudio){
            m.soundRam[15]=value&0xFF;AudioCommand();return true;
        }
        if(profile.restoreGemVersusMusic){
            // Anthology's VS requests select empty entries in the recovered
            // QSound bank. Route them to its original one- and two-player cues.
            switch(word(m.soundRam)){
            case 0x0403: put(m.soundRam,0x000c); break;
            case 0x0404: put(m.soundRam,0x000f); break;
            }
        }
    }
    if(at>=profile.portBase&&at-profile.portBase<=profile.portBytes-2){
        auto *p=portRam.data()+at-profile.portBase;put(p,combine(word(p),value,mask));return true;
    }
    if (profile.graftPlaneSwitches && at >= 0x804200 && at < 0x804206) {
        const auto layer = (at - 0x804200) / 2;
        auto &base = graftPlaneRegisters[layer];
        base = combine(base, value, mask);
        m.video.anthologyPlaneBases[layer] = uint32_t(base & 0x07ff) << 16;
        return true;
    }
    if (at >= 0x804102 && at <= 0x804106) {
        unsigned plane = (at - 0x804102) / 2;
        SetPlane(plane, combine(m.cpsA[plane + 1], value, mask));
        return false;
    }
    if (at >= 0x900000 && at < 0x930000) {
        auto *p = m.videoRam.data() + at - 0x900000;
        const uint32_t i = (at - 0x900000) / 2;
        rawVideo[i] = combine(rawValid[i] ? rawVideo[i] : word(p), value, mask);
        rawValid[i] = 1;
        uint16_t out = rawVideo[i];
        for (unsigned plane = 0; plane < 3; ++plane)
            if (at >= bases[plane] && at < bases[plane] + 0x4000 && !((at - bases[plane]) & 2)) {
                out = ConvertPlane(plane, out); break;
            }
        put(p, out);
        return true;
    }
    if (at >= 0x700000 && at < 0x710000) {
        uint32_t i = (at - 0x700000) / 2;
        objects[i] = combine(objects[i], value, mask);
        ages[i] = m.frame;
        if ((at & 7) == 2 && objects[i] == 0x8000 && objects[i-1] == 0x8000)
            Publish(at < 0x708000 ? 0x700000 : 0x708000, at - 2);
        return true;
    }
    return false;
}
void Ro3Resources::Publish(uint32_t page, uint32_t end) {
    uint32_t ptr = profile.animationPointer?
        (uint32_t(m.Read16(profile.animationPointer)) << 16) | m.Read16(profile.animationPointer+2):0;
    if (!ptr) animationBank = profile.defaultAnimation;
    else if (auto a = animations.find(ptr); a != animations.end()) animationBank = a->second;
    std::array<const std::vector<uint32_t> *, 8> slot = {};
    auto numbered = [&](int id) { return Bank("f" + std::to_string(id)); };
    slot[0] = numbered(profile.commonBank); slot[1] = Bank("plan2"); slot[4] = numbered(animationBank);
    if (profile.graftPlaneSwitches && (graftPlaneRegisters[0] == 0x400 || (graftPlaneRegisters[0] & 0x8000)))
        slot[0] = numbered(351);
    if(profile.auxiliaryBank)slot[5]=numbered(profile.auxiliaryBank);
    if(profile.staticObjectBanks[0]){
        for(unsigned i=0;i<slot.size();++i)slot[i]=numbered(profile.staticObjectBanks[i]);
    }else if(profile.flatObjects){
        slot.fill(numbered(profile.commonBank));
    }else if(profile.alpha2Banks){
        // Original ro8 loader slots: common, planes, e228, e249. Player
        // streams are distinct; the original object tags select these slots.
        slot[2]=numbered(228);slot[3]=numbered(249);
        slot[4]=numbered(characters[m.Read8(0xFF8400+profile.characterByte)]);
        slot[5]=numbered(characters[m.Read8(0xFF8800+profile.characterByte)]);
    }else if(profile.fixedGoldBanks){
        slot[2]=numbered(530);slot[3]=numbered(531);slot[4]=nullptr;
    }else{
        slot[2] = numbered(characters[m.Read8(0xFF8400+profile.characterByte)]);
        slot[3] = numbered(characters[m.Read8(0xFF8800+profile.characterByte)]);
        if (m.Read8(0xFF8C01)) slot[6] = numbered(characters[m.Read8(0xFF8C00+profile.characterByte)]);
        if (m.Read8(0xFF9001)) slot[7] = numbered(characters[m.Read8(0xFF9000+profile.characterByte)]);
    }
    std::vector<uint16_t> output;
    const auto phase = m.Read16(0xff8000);
    const bool maxRoster = profile.graftPlaneSwitches && phase == 2 && m.Read16(0xff8004) == 2;
    const bool montage = m.video.anthologyMontageLighting && (phase == 0x10 || phase == 0x28) &&
                         m.Read16(0xff8004) == 10;
    const unsigned montagePart = montage ? m.Read16(0xff8008) : 0;
    const bool fireWipe = m.video.anthologyMontageLighting && (phase == 0x10 || phase == 0x28) &&
                          m.Read16(0xff8004) == 0 && m.Read16(0xff8008) == 12;
    const unsigned secondFighter=m.Read8(0xff8903);
    const bool secondGoldBank=profile.nativeAnthologyAudio&&secondFighter>=0x60u&&secondFighter<0x80u;
    for (uint32_t at = page; at + 8 <= end; at += 8) {
        unsigned i = (at - 0x700000) / 2;
        if (ages[i] < int64_t(m.frame) - 3) continue;
        auto x = objects[i], y = objects[i+1], code = objects[i+2], attr = objects[i+3];
        const unsigned bank = (y >> 13) & 7;
        auto table = slot[bank];
        // Gold-era Hyper actors retain the original shared bank-2 tag on
        // both sides. Their five per-player CLUTs identify the P2 stream;
        // resolve it through P2's atlas before expanding the native block.
        const unsigned palette=attr&31u;
        if(secondGoldBank&&bank==2&&palette>=5u&&palette<10u)table=slot[3];
        const bool sweep = (montagePart == 4 || montagePart == 6) &&
                           bank == 1 && (attr & 0xff1f) == 0x0716;
        const bool flame = fireWipe && (x >> 13) == 7 && (attr & 0x9f) == 0;
        const uint16_t presentation = sweep || flame ? cps2recomp::Video::kOpeningObject : 0;
        if (montagePart == 10 && bank == 3) {
            // The original orange-burst actor and debris share this raster
            // origin. Preserve their relative motion and the live scroll.
            x = (x & 0xfc00) | ((x + 68) & 0x3ff);
            y = (y & 0xfc00) | ((y + 128) & 0x3ff);
        }
        unsigned nx = ((attr >> 8) & 15) + 1, ny = ((attr >> 12) & 15) + 1;
        for (unsigned row = 0; row < ny; ++row) for (unsigned col = 0; col < nx; ++col) {
            const unsigned cx = (attr & 0x20) ? nx - 1 - col : col;
            const unsigned cy = (attr & 0x40) ? ny - 1 - row : row;
            // A plain Gem Fighter block wraps inside its sixteen-tile row.
            const unsigned firstRow = profile.wrapUnflippedObjects && !(attr & 0x60)
                ? (code & ~15u) | ((code + cx) & 15u) : code + cx;
            unsigned local = firstRow + 16 * cy;
            if (!table || local >= table->size() || (*table)[local] == 0xFFFFFFFF) { ++missing; continue; }
            uint32_t global = (*table)[local];
            if (output.size() >= 1023 * 4) { ++truncated; continue; }
            uint16_t flip = ((global & 0x20000000) ? 0x20 : 0) | ((global & 0x40000000) ? 0x40 : 0);
            global &= 0xFFFFF;
            const uint16_t screenX = ((x + col * 16) & 0x3FF) | (x & 0xE000) | presentation;
            const uint16_t screenY = (y + row * 16) & 0x3FF;
            auto append = [&](uint32_t tile, uint16_t palette, int dx = 0) {
                output.insert(output.end(), {
                    uint16_t((screenX & 0xF000) | ((screenX + dx) & 0x3FF) | ((tile >> 18) & 3) << 10),
                    uint16_t(screenY | ((tile >> 16) & 3) << 13),
                    uint16_t(tile), palette
                });
            };
            if (maxRoster && output.size() < 1022 * 4) {
                constexpr uint32_t firstPortraitTile = 0xBC5FF;
                constexpr uint32_t portraitRowStride = 0x10;
                const auto offset = global - firstPortraitTile;
                if (offset < 8 || (offset >= portraitRowStride && offset < portraitRowStride + 8)) {
                    // Use the same tiled gray panel and palette as the other roster cells.
                    const auto panel = 0x6B5CC + (offset & (portraitRowStride | 1));
                    append(panel, uint16_t((attr & 0x80) | 0x16));
                }
            }
            append(global, (attr & 0xFF) ^ flip);
            if (maxRoster && global >= 0x69680 && global < 0x6969A &&
                ((attr & 31) == 29 || (attr & 31) == 30) && output.size() < 1023 * 4) {
                // Extend the repeating selector banner using its own tiles.
                // Copying composed pixels also repeats the player portraits.
                constexpr int period = 320;
                const int origin = (attr & 0x80) ? 0 : m.objectRegs[4];
                const int px = ((int(screenX) - origin + 128) & 0x3FF) - 128;
                if (px - period > -80 && px - period < 0)
                    append(global,(attr & 0xFF) ^ flip,-period);
                else if (px + period >= 384 && px + period < 448)
                    append(global,(attr & 0xFF) ^ flip,period);
            }
            ++tiles;
        }
    }
    output.insert(output.end(), {0x8000, 0x8000, 0, 0});
    for (unsigned bank = 0; bank < 2; ++bank)
        for (size_t i = 0; i < output.size(); ++i) put(m.objectRam.data() + bank * 0x2000 + i * 2, output[i]);
    ++lists;
}
void Ro3Resources::Serialize(cps2recomp::Archive &ar,bool includePortRam) {
    ar.Vec(objects); ar.Vec(ages); ar.Vec(rawVideo); ar.Vec(rawValid);
    ar.Pod(bases); ar.Pod(animationBank);
    if (profile.graftPlaneSwitches) {
        ar.Pod(graftPlaneRegisters);
        for (size_t i = 0; i < graftPlaneRegisters.size(); ++i)
            m.video.anthologyPlaneBases[i] = uint32_t(graftPlaneRegisters[i] & 0x07ff) << 16;
    }
    ar.Pod(lists); ar.Pod(tiles); ar.Pod(missing); ar.Pod(truncated);
    if(includePortRam){ar.Vec(portRam);ar.Check(portRam.size()==profile.portBytes);}
    if(hyperAudio)hyperAudio->Serialize(ar);
}
void Ro3Resources::SerializeGemFighterVideo(cps2recomp::Archive &ar) {
    ar.Pod(queuedGemScrollPage);
    ar.Check(!queuedGemScrollPage || gemStageScrollPage(queuedGemScrollPage));
}
void Ro3Resources::AudioFrame(){
    if(hyperAudio)hyperAudio->Frame(m.audio);
    else if(profile.nativeAnthologyAudio&&m.frame){
        const auto samples=hyperAudioFramesAt(m.frame)-hyperAudioFramesAt(m.frame-1);
        m.audio.assign(samples*2,0);
    }
}
void Ro3Resources::AudioCommand(){
    if(hyperAudio)hyperAudio->Command();
    else if(profile.nativeAnthologyAudio)m.soundRam[15]=0xFF;
}
}
