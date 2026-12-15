#include "../src/native_x_audio.h"
#include <fstream>
#include <iostream>
int main(int argc,char **argv)try{
    if(argc!=3)return 2;
    unsigned count=0;size_t total=0;
    for(unsigned n=313;n<=346;++n){
        char name[32];std::snprintf(name,sizeof(name),"X_%04u.raw",n);
        auto data=alpha::ReadHyperAudio(std::filesystem::path(argv[1])/name,32*1024*1024);
        std::ifstream input(std::filesystem::path(argv[2])/name,std::ios::binary);
        std::vector<uint8_t> original((std::istreambuf_iterator<char>(input)),{});
        if(!input||original!=data)throw std::runtime_error("Original X audio differs: "+std::string(name));
        total+=data.size();++count;
    }
    std::cout<<"X_AUDIO_OK original_banks="<<count<<" exact_original_bytes="<<total<<" channel_reduction=0\n";
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
