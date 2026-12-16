#include "../src/hyper_audio_backend.h"
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace alpha::hyper_backend {
struct NativeSoundTest {
    static unsigned musicVoices(const NativeSound& sound){
        return std::count_if(sound.voices.begin(),sound.voices.end(),[](const auto& voice){return voice.role==1;});
    }
};
}

int main(int argc,char **argv) try {
    if(argc!=2)return 2;
    using alpha::hyper_backend::NativeSound;using alpha::hyper_backend::NativeSoundTest;
    const std::filesystem::path root=argv[1];
    const auto file=[&](const std::string& name){std::ifstream f(root/name,std::ios::binary);
        if(!f)throw std::runtime_error("Missing original audio fixture "+name);
        return std::vector<uint8_t>(std::istreambuf_iterator<char>(f),{});};
    const auto table=file("commands.bin"),shouts=file("shouts.bin");
    const auto stream=[&](const std::string& name){return alpha::OpenHyperMusic(root/name);};
    NativeSound sound(file,stream),restored(file,stream);std::array<uint8_t,16> mailbox{};
    const auto byte=[&](uint32_t at)->uint8_t{
        if(at>=0xbe0001&&at<=0xbe001f&&(at&1))return mailbox[(at-0xbe0001)/2];
        if(at>=0x5cb300&&at<0x5d4300)return table.at(at-0x5cb300);
        if(at>=0x5d4380&&at<0x5d43c8)return shouts.at(at-0x5d4380);
        if(at==0x19d0839||at==0x19d083a)return 0;
        throw std::runtime_error("Unexpected mailbox read");};
    const auto command=[&](unsigned cue,unsigned level=0,unsigned speed=0){
        mailbox={};mailbox[0]=cue>>8;mailbox[1]=cue;mailbox[2]=level;mailbox[3]=speed>>8;mailbox[4]=speed;
        sound.command(byte,0);};
    std::array<int16_t,1610> pcm{},copy{};
    command(0x41); // Real stage request from the failing match.
    for(unsigned frame=0;frame<30;++frame)sound.mix(pcm.data(),805,48000);
    command(0xff07,0,0xffff);sound.mix(pcm.data(),805,48000);
    command(0xff06,255,0x200); // Actual nonzero post-KO restore request.
    for(unsigned frame=0;frame<64;++frame)sound.mix(pcm.data(),805,48000);
    std::vector<uint8_t> state;cps2recomp::Archive save(state,true),load(state,false);
    sound.serialize(save);restored.serialize(load);
    if(!load.Ok()||!load.AtEnd())throw std::runtime_error("Fade snapshot rejected");
    uint64_t energy=0;
    for(unsigned frame=64;frame<220;++frame){
        sound.mix(pcm.data(),805,48000);restored.mix(copy.data(),805,48000);
        if(pcm!=copy)throw std::runtime_error("Restored fade diverged");
        if(frame>=128)for(auto sample:pcm)energy+=std::abs(int(sample));
    }
    if(NativeSoundTest::musicVoices(sound)!=1||!energy)
        throw std::runtime_error("Nonzero post-match fade removed the stage music");
    command(0xff06,0,0x200);
    for(unsigned frame=0;frame<130;++frame)sound.mix(pcm.data(),805,48000);
    if(NativeSoundTest::musicVoices(sound))throw std::runtime_error("Zero-level stop fade left music alive");
    std::cout<<"Nonzero restore survives; zero-level fade stops; mid-fade snapshot PCM matches; energy="<<energy<<'\n';
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
