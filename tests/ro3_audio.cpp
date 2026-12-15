#include "../src/sound_preview.h"
#include "../src/audio_output.h"
#include "../src/presentation_options.h"
#include <iostream>
#include <algorithm>
#include <sodium.h>

void check(bool ok,const char *why){if(!ok)throw std::runtime_error(why);}
int main(int argc,char **argv)try{
    if(argc<2||argc>3)return 2;bool allSounds=argc==3&&std::string(argv[2])=="--all-sounds";auto assets=std::make_shared<alpha::Assets>(argv[1]);
    alpha::NativeGame active(assets);for(unsigned n=0;n<120;++n)active.step({});auto before=active.save();
    alpha::SoundPreview native(assets),reference(assets,cps2recomp::Z80::Mode::Blocks);
    unsigned frames=0;std::array<uint8_t,32> previous{};
    std::vector<unsigned> sounds{9,10,13,47,48};unsigned perSound=120;
    if(assets->gold)sounds={1,2,3,47,48};
    if(allSounds){sounds.clear();for(unsigned n=0;n<alpha::SoundPreview::count(*assets);++n)sounds.push_back(n);perSound=60;}
    for(unsigned sound:sounds){
        native.play(sound);reference.play(sound);uint64_t energy=0;std::vector<int16_t> all;
        std::cout<<"Sound preview ID "<<sound<<" started."<<std::endl;
        for(unsigned n=0;n<perSound;++n){auto a=native.step(),b=reference.step();check(a==b,"Sound preview native/reference mismatch");for(auto s:a)energy+=int64_t(s)*s;all.insert(all.end(),a.begin(),a.end());++frames;}
        std::array<uint8_t,32> digest;crypto_hash_sha256(digest.data(),reinterpret_cast<const uint8_t *>(all.data()),all.size()*2);
        if(assets->gold?(sound>=1&&sound<=3):(sound==9||sound==10||sound==13)){check(energy>1000000,"Named music produced silence");check(digest!=previous,"Different tracks produced identical PCM");}previous=digest;
        auto unchanged=all;alpha::ProcessAudioOutput(unchanged,false,100);check(unchanged==all,"Stereo 100% altered PCM");
        auto mute=all;alpha::ProcessAudioOutput(mute,false,0);check(std::all_of(mute.begin(),mute.end(),[](auto n){return n==0;}),"Zero volume was audible");
        auto mono=all;alpha::ProcessAudioOutput(mono,true,100);for(size_t n=0;n<mono.size();n+=2)check(mono[n]==mono[n+1],"Mono output differs between channels");
        auto half=all;alpha::ProcessAudioOutput(half,false,50);uint64_t absolute=0,halfAbsolute=0;for(size_t n=0;n<all.size();++n){absolute+=std::abs(int(all[n]));halfAbsolute+=std::abs(int(half[n]));}check(2*halfAbsolute<=absolute&&absolute-2*halfAbsolute<=all.size(),"Half volume exceeds one-LSB quantization bound");
        std::cout<<"Sound "<<sound<<" samples="<<all.size()/2<<" energy="<<energy<<" matched reference; output gain/mono checks passed."<<std::endl;
    }
    check(active.save()==before,"Sound test changed the active game");check(native.interpreted()==0,"Sound preview used interpreter");
    bool rejectedSound=false;try{native.play(alpha::SoundPreview::count(*assets));}catch(const std::exception&){rejectedSound=true;}check(rejectedSound,"Out-of-range sound was accepted");
    auto old=alpha::PresentationOptions::decode("ALPHA1\n1 1\n");check(old.original&&old.muted&&!old.mono&&old.volume==100&&!old.fullscreen,"PA001 settings migration failed");
    alpha::PresentationOptions settings{false,true,true,true,35};check(alpha::PresentationOptions::decode(settings.encode())==settings,"Presentation settings persistence mismatch");
    for(auto bad:{std::string("ALPHA2 0 0 0 101 0"),std::string("ALPHA2 2 0 0 100 0"),std::string("ALPHA2 0"),settings.encode()+"junk"}){bool rejected=false;try{alpha::PresentationOptions::decode(bad);}catch(const std::exception&){rejected=true;}check(rejected,"Invalid presentation settings accepted");}
    std::cout<<"Sound preview "<<frames<<"/"<<sounds.size()*perSound<<" native/reference frames passed; active game unchanged; native interpreted=0; legacy and invalid settings checks passed.\n";
    return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<"\n";return 3;}
