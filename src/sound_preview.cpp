#include "sound_preview.h"
#include <stdexcept>

namespace alpha {
SoundPreview::SoundPreview(std::shared_ptr<const Assets> assets,cps2recomp::Z80::Mode cpuMode)
    :player(std::move(assets)),mode(cpuMode) {
    player.machine().drawing=false;
    if(player.data().gemfighter){
        const auto &rom=player.data().rom.soundProgram;
        if(rom.size()<=0x9001||rom[0x9000]!=7||rom[0x9001]!=0xED)
            throw std::runtime_error("Gem Fighter sound table changed");
    }
    if(player.data().alpha1){
        const auto &rom=player.data().rom.soundProgram;
        if(rom.size()<=0x9001||rom[0x9000]!=3||rom[0x9001]!=0)
            throw std::runtime_error("Alpha sound table changed");
    }
    if(player.data().alpha2Audio()){
        const auto &rom=player.data().rom.soundProgram;
        // The original 1.05C driver reads its big-endian song count at
        // bank 0's 9000 (0209..021A), then wraps requests modulo that count.
        if(rom.size()<=0x9001||rom[0x9000]!=4||rom[0x9001]!=0)
            throw std::runtime_error("Alpha 2 sound table changed");
    }
    // Use each game's actual initialization and sound-driver handshake.
    for(unsigned n=0;n<120;++n)player.step({});
    prepared=player.save();
}
void SoundPreview::play(unsigned sound) {
    if(sound>=count(player.data()))throw std::runtime_error("Invalid sound ID");
    player.load(prepared);player.machine().drawing=false;player.machine().soundMode=mode;
    pending.clear();
    auto request=[&](unsigned id){std::array<uint8_t,16> p{};p[0]=id>>8;p[1]=id;p[2]=0xFF;pending.push_back(p);};
    request(0xFF00); // stop every previous voice
    request(0xFF07); // full music level; the highest third-byte value means full
    pending.back()[3]=pending.back()[4]=0xFF;
    request(sound);active=true;
}
std::vector<int16_t> SoundPreview::step() {
    if(!active)return {};
    auto &m=player.machine();
    if(!pending.empty()&&player.previewRequest(pending.front()))pending.pop_front();
    player.previewAudioFrame();
    auto out=std::move(m.audio);m.audio.clear();return out;
}
}
