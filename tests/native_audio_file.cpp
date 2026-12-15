#include "../src/native_audio_file.h"
#include <array>
#include <fstream>
#include <iostream>
namespace fs=std::filesystem;
void need(bool value,const char *reason){if(!value)throw std::runtime_error(reason);}
int main(int argc,char **argv)try{
    if(argc!=2)return 2;
    const auto original=fs::current_path(),root=fs::absolute(argv[1]);fs::create_directories(root);
    const auto folder=root/fs::path(u8"original 音声")/std::string(180,'x')/std::string(100,'y');
    fs::create_directories(folder);const auto path=folder/"Y_0002.adx";
    std::vector<uint8_t> bytes(819200);for(size_t i=0;i<bytes.size();++i)bytes[i]=uint8_t(i*17+(i>>8));
    {std::ofstream out(path,std::ios::binary);out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());need(bool(out),"fixture write");}
    fs::current_path(root);alpha::FileAudioStream file(fs::relative(path,root));
    fs::current_path(original);need(file.size()==bytes.size()&&file.resident_bytes()==0,"lazy open/size");
    for(auto [offset,count]:std::array<std::pair<size_t,size_t>,5>{{{0,64},{20000,87},{16,16},{bytes.size()-1,1},{40000,20000}}}){
        std::vector<uint8_t> actual(count);file.read(offset,actual.data(),count);
        need(std::equal(actual.begin(),actual.end(),bytes.begin()+offset),"forward/backward cached bytes differ");
    }
    file.read(file.size(),nullptr,0);
    unsigned rejected=0;for(auto [offset,count]:std::array<std::pair<size_t,size_t>,2>{{{file.size()+1,0},{file.size()-1,2}}}){
        try{uint8_t out[2];file.read(offset,out,count);}catch(const std::exception&){++rejected;}
    }
    need(rejected==2,"invalid range accepted");
    try{alpha::FileAudioStream missing(root/"does-not-exist.adx");throw std::logic_error("missing file accepted");}
    catch(const std::runtime_error &e){need(std::string(e.what()).find("does-not-exist.adx")!=std::string::npos,"missing file lost diagnostic path");}
    const auto empty=root/"empty.adx",large=root/"large.adx";
    {std::ofstream out(empty,std::ios::binary);}
    {std::ofstream out(large,std::ios::binary);out.seekp(32*1024*1024);out.put(0);}
    rejected=0;for(const auto &p:{empty,large})try{alpha::FileAudioStream invalid(p);}catch(const std::runtime_error&){++rejected;}
    need(rejected==2,"invalid music size accepted");fs::remove_all(root);
    std::cout<<"Native music files: Unicode/deep path, directory change, five exact cached reads, zero-length EOF, two range rejections, missing-file diagnostic, empty/oversize rejections passed.\n";
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
