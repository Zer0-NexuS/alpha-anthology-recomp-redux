#include "hyper_audio.h"
#include "hyper_audio_backend.h"
#include "native_audio_file.h"
#include "native_opus_stream.h"
#include "native_x_audio.h"
#include "hyper_result_cue.h"
#include "../third_party/cps2recomp/machine/machine.h"
#include <fstream>
#include <future>
#include <chrono>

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
    using Stream=std::shared_ptr<NativeAudioStream>;
    std::future<Stream> pending;
    std::string pendingName;
    unsigned preparedCue=0xffff;
    hyper_backend::NativeSound sound;
    uint64_t samples=0;
    Impl(cps2recomp::Machine& machine,const std::filesystem::path& path,std::span<const uint8_t> maxVoices):board(machine),directory(path),
        commands(readAudio(path/"commands.bin",4608*8)),shouts(readAudio(path/"shouts.bin",0x48)),
        sound([path](const std::string& name){return readAudio(path/name);},
              [this](const std::string& name){return takeStream(name);}){
        if(commands.size()!=4608*8||shouts.size()!=0x48)throw std::runtime_error("Invalid HYPER audio table sizes");
        if(!maxVoices.empty()) sound.loadMaxVoices(maxVoices);
    }
    Stream takeStream(const std::string& name){
        // Never substitute a track. The original command is authoritative.
        if(pending.valid() && name==pendingName){
            if(std::getenv("HYPER_AUDIO_TRACE"))
                std::fprintf(stderr,"HYPER_TAKE frame=%llu %s ready=%d\n",
                    (unsigned long long)board.frame,name.c_str(),
                    int(pending.wait_for(std::chrono::seconds(0))==std::future_status::ready));
            try{return pending.get();}
            catch(const std::exception&){ /* Retry a transient open at the actual cue. */ }
        }
        return OpenHyperMusic(directory/name);
    }
    void prepareBattle(){
        // Both native selectors store the resolved command at A5-$3c48
        // (FF43B8) before the announcer. Read the same command table used
        // by NativeSound. All playback and mixing still occur on the board.
        const bool opening=board.Read16(0xff8000)==2 && board.Read16(0xff8004)==4
            && board.Read16(0xff8008)==6 && (board.Read16(0xff800c)==2 || board.Read16(0xff800c)==4);
        if(!opening){
            preparedCue=0xffff;
            // If a match was cancelled, release speculative media when
            // ready. A loader must never outlive its own audio device.
            if(pending.valid() && board.Read16(0xff8004)!=4 &&
               pending.wait_for(std::chrono::seconds(0))==std::future_status::ready)
                pending={};
            return;
        }
        const unsigned cue=board.Read16(0xff43b8);
        if(!cue || cue==preparedCue || cue>=commands.size()/8)return;
        const auto* row=commands.data()+8*cue;
        if((row[0]&127)!=1)return;
        const unsigned id=row[4]+((row[6]&127u)<<8);
        if(sound.hasMusic(id)){preparedCue=cue;return;}
        char tag[32];std::snprintf(tag,sizeof(tag),"Y_%04u.adx",id);
        if(pending.valid()){
            if(pendingName==tag){preparedCue=cue;return;}
            if(pending.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
            pending={}; // Never relabel a previous track if the next launch fails.
        }
        preparedCue=cue;
        pendingName=tag;
        // One request per mixer. The worker owns only a path and a new
        // decoder, never RAM, voices or a reference to the current match.
        // Future destruction joins any outstanding read at teardown.
        try{
            pending=std::async(std::launch::async,[file=directory/tag]{
                auto stream=OpenHyperMusic(file);
                // Prime compact playback through the first 48 kHz field.
                // pcmFrame caches samples without advancing a voice.
                if(auto pcm=std::dynamic_pointer_cast<MusicPcmStream>(stream))
                    pcm->pcmFrame(805);
                else{
                    std::array<uint8_t,64> header{};
                    stream->read(0,header.data(),std::min(header.size(),stream->size()));
                }
                return stream;
            });
            if(std::getenv("HYPER_AUDIO_TRACE"))
                std::fprintf(stderr,"HYPER_PREPARE frame=%llu %s\n",(unsigned long long)board.frame,tag);
        }catch(const std::system_error&){ /* Keep the normal synchronous path if no worker is available. */ }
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
    impl->prepareBattle();
    impl->sound.mix(output.data(),output.size()/2,48000);impl->samples=until;
}
void HyperAudio::Serialize(cps2recomp::Archive& ar){ar.Pod(impl->samples);impl->sound.serialize(ar);}
}
