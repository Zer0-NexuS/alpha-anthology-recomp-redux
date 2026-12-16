#include "hyper_audio.h"
#include "hyper_audio_backend.h"
#include "native_audio_file.h"
#include "native_opus_stream.h"
#include "native_x_audio.h"
#include "hyper_result_cue.h"
#include "../third_party/cps2recomp/machine/machine.h"
#include <fstream>

namespace alpha {
namespace {
std::vector<uint8_t> readAudio(const std::filesystem::path& path,size_t limit=32*1024*1024){
    return ReadHyperAudio(path,limit);
}
}
struct HyperAudio::Impl {
    cps2recomp::Machine& board;
    std::filesystem::path directory;
    std::vector<uint8_t> commands,shouts;
    hyper_backend::NativeSound sound;
    uint64_t samples=0;
    Impl(cps2recomp::Machine& machine,const std::filesystem::path& path,std::span<const uint8_t> maxVoices):board(machine),directory(path),
        commands(readAudio(path/"commands.bin",4608*8)),shouts(readAudio(path/"shouts.bin",0x48)),
        sound([path](const std::string& name){return readAudio(path/name);},
              [path](const std::string& name){return OpenHyperMusic(path/name);}){
        if(commands.size()!=4608*8||shouts.size()!=0x48)throw std::runtime_error("Invalid HYPER audio table sizes");
        if(!maxVoices.empty()) sound.loadMaxVoices(maxVoices);
    }
    uint8_t byte(uint32_t at){
        if(at>=0xBE0001&&at<=0xBE001F&&(at&1))return board.soundRam[(at-0xBE0001)/2];
        if(at>=0x5CB300&&at<0x5D4300)return commands[at-0x5CB300];
        if(at>=0x5D4380&&at<0x5D43C8)return shouts[at-0x5D4380];
        // The original shared selector's base-character records correspond
        // to the actor's +116 base ID. The recovered CPS2 byte lane is XOR 1.
        if(at==0x19D0839||at==0x19D083A)return board.Read8(0xFF8517+(at-0x19D0839)*0x400);
        throw std::runtime_error("Unmapped original HYPER audio byte: "+std::to_string(at));
    }
};
HyperAudio::HyperAudio(cps2recomp::Machine& board,const std::filesystem::path& directory,std::span<const uint8_t> maxVoices)
    :impl(std::make_unique<Impl>(board,directory,maxVoices)){}
HyperAudio::~HyperAudio()=default;
void HyperAudio::Command(){
    const uint16_t requested=(uint16_t(impl->board.soundRam[0])<<8)|impl->board.soundRam[1];
    const uint16_t resolved=hyperResultCue(requested,impl->board);
    if(resolved!=requested&&std::getenv("HYPER_AUDIO_TRACE"))
        std::fprintf(stderr,"HYPER_RESULT_CUE frame=%llu requested=%04x delivered=%04x\n",
                     (unsigned long long)impl->board.frame,requested,resolved);
    impl->sound.command([this,resolved](uint32_t at){
        if(at==0xbe0001)return uint8_t(resolved>>8);
        if(at==0xbe0003)return uint8_t(resolved);
        return impl->byte(at);
    },impl->board.frame);
    impl->board.soundRam[15]=0xFF;
}
void HyperAudio::Frame(std::vector<int16_t>& output){
    const uint64_t until=hyperAudioFramesAt(impl->board.frame);
    if(until<impl->samples||until-impl->samples>1610)throw std::runtime_error("HYPER audio clock discontinuity");
    output.resize((until-impl->samples)*2);
    impl->sound.mix(output.data(),output.size()/2,48000);impl->samples=until;
}
void HyperAudio::Serialize(cps2recomp::Archive& ar){ar.Pod(impl->samples);impl->sound.serialize(ar);}
}
