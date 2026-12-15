#include "../src/hyper_audio_backend.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <span>

using alpha::hyper_backend::NativeSound;
using Bytes=std::vector<uint8_t>;
static Bytes read(const std::filesystem::path& path){
    std::ifstream file(path,std::ios::binary);
    if(!file)throw std::runtime_error("Missing audio fixture: "+path.string());
    return Bytes(std::istreambuf_iterator<char>(file),{});
}
static Bytes save(NativeSound& sound){Bytes data;cps2recomp::Archive ar(data,true);sound.serialize(ar);if(!ar.Ok())throw std::runtime_error("Audio snapshot failed");return data;}
int main(int argc,char** argv)try{
    if(argc!=3)throw std::runtime_error("usage: hyper_audio_decoders audio-directory output-directory");
    const std::filesystem::path directory=argv[1],output=argv[2];std::filesystem::create_directories(output);
    for(unsigned id:{1,2,56}){
        char name[32];std::snprintf(name,sizeof(name),"Y_%04u.adx",id);
        auto pcm=NativeSound::decode_adx(read(directory/name));
        std::ofstream file(output/(std::string(name)+".s16le"),std::ios::binary);
        file.write(reinterpret_cast<const char*>(pcm.data()),pcm.size()*2);
        if(!file)throw std::runtime_error("PCM fixture write failed");
        std::cout<<name<<" decoded channel-samples="<<pcm.size()<<'\n';
    }
    auto loader=[&](const std::string& name){return read(directory/name);};
    NativeSound active(loader);const auto commands=read(directory/"commands.bin"),shouts=read(directory/"shouts.bin");
    std::array<uint8_t,16> mailbox{};
    auto byte=[&](uint32_t at)->uint8_t{
        if(at>=0xBE0001&&at<=0xBE001F&&(at&1))return mailbox[(at-0xBE0001)/2];
        if(at>=0x5CB300&&at<0x5D4300)return commands.at(at-0x5CB300);
        if(at>=0x5D4380&&at<0x5D43C8)return shouts.at(at-0x5D4380);
        if(at==0x19D0839||at==0x19D083A)return at-0x19D0839;
        throw std::runtime_error("Unexpected source audio address");
    };
    NativeSound sweep(loader);unsigned nonMusic=0,empty=0,announcers=0,effects=0;
    std::vector<int16_t> firstFrame(805*2);
    for(unsigned id=0;id<4608;++id){
        const unsigned kind=commands[id*8]&127;if(kind==1)continue;
        mailbox={};mailbox[0]=0xFF;sweep.command(byte,id);
        mailbox={};mailbox[0]=id>>8;mailbox[1]=id;mailbox[7]=16;
        sweep.command(byte,id);sweep.mix(firstFrame.data(),805,48000);
        ++nonMusic;if(!kind)++empty;else if(kind==2)++announcers;else ++effects;
    }
    if(nonMusic!=4044||empty!=545||announcers!=55||effects!=3444||sweep.unmapped)
        throw std::runtime_error("Original non-music command routing audit differs");
    std::cout<<"Original HYPER command audit: 4044/4044 non-music rows dispatched and mixed; 3444 effects/voices, 55 announcers, 545 original empty rows; no unmapped commands.\n";
    auto command=[&](unsigned id){mailbox[0]=id>>8;mailbox[1]=id;mailbox[7]=16;mailbox[15]=0;active.command(byte,0);};
    command(2);command(0x11E);command(0xC1);
    std::vector<int16_t> warm(805*2);for(unsigned frame=0;frame<17;++frame)active.mix(warm.data(),805,48000);
    const auto snapshot=save(active);NativeSound cold(loader);auto copy=snapshot;cps2recomp::Archive ar(copy,false);cold.serialize(ar);
    if(!ar.Ok()||!ar.AtEnd()||save(cold)!=snapshot)throw std::runtime_error("Cold audio snapshot identity differs");
    uint64_t energy=0;
    for(unsigned frame=0;frame<90;++frame){
        const unsigned count=frame%7?805:804;std::vector<int16_t> a(count*2),b(count*2);
        active.mix(a.data(),count,48000);cold.mix(b.data(),count,48000);
        if(a!=b||save(active)!=save(cold))throw std::runtime_error("Cold audio playback diverged");
        for(auto sample:a)energy+=std::abs(int(sample));
    }
    if(!energy||active.unmapped)throw std::runtime_error("Original audio route is silent or unmapped");
    std::cout<<"Original HYPER audio: 90/90 cold-restored PCM buffers and playback states match; energy="<<energy<<'\n';
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
