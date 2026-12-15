// Original HYPER music bytes, anchored to one absolute installation path.
#pragma once
#include "../third_party/hyper_checkpoint_reference/windows_port/native_stream.hpp"
#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace alpha {
class FileAudioStream final : public NativeAudioStream {
    std::filesystem::path path;
#ifdef _WIN32
    struct CloseFile {void operator()(void *handle) const noexcept {if(handle)CloseHandle(handle);}};
    std::unique_ptr<void,CloseFile> file;
#else
    std::ifstream file;
#endif
    size_t length=0;
    std::vector<uint8_t> cache;
    std::string error(const char *operation,unsigned long code)const{
        const auto name=path.u8string();
        return std::string("HYPER music ")+operation+": "+
            std::string(reinterpret_cast<const char*>(name.data()),name.size())+
#ifdef _WIN32
            " (Windows error "+std::to_string(code)+")";
#else
            " (file error "+std::to_string(code)+")";
#endif
    }
    void readNext(uint8_t *destination,size_t count){
#ifdef _WIN32
        while(count){
            DWORD got=0;
            if(!ReadFile(file.get(),destination,DWORD(count),&got,nullptr)){
                const DWORD code=GetLastError();throw std::runtime_error(error("read failed",code));
            }
            if(!got)throw std::runtime_error(error("ended before its declared size",ERROR_HANDLE_EOF));
            destination+=got;count-=got;
        }
#else
        if(!file.read(reinterpret_cast<char*>(destination),std::streamsize(count)))
            throw std::runtime_error(error("read failed",unsigned(errno)));
#endif
    }
public:
    explicit FileAudioStream(const std::filesystem::path &source)
        :path(std::filesystem::absolute(source).lexically_normal()){
        uint64_t bytes=0;
#ifdef _WIN32
        // Use the native Unicode file API, including deep installation paths.
        auto native=path.native();
        if(native.size()>=248&&native.rfind(L"\\\\?\\",0)!=0)
            native=native.rfind(L"\\\\",0)==0?L"\\\\?\\UNC\\"+native.substr(2):L"\\\\?\\"+native;
        HANDLE handle=CreateFileW(native.c_str(),GENERIC_READ,
            FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL|FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
        if(handle==INVALID_HANDLE_VALUE){const DWORD code=GetLastError();throw std::runtime_error(error("open failed",code));}
        file.reset(handle);LARGE_INTEGER size{};
        if(!GetFileSizeEx(file.get(),&size)){const DWORD code=GetLastError();throw std::runtime_error(error("size query failed",code));}
        bytes=uint64_t(size.QuadPart);
#else
        file.open(path,std::ios::binary|std::ios::ate);
        if(!file){const auto code=unsigned(errno);throw std::runtime_error(error("open failed",code));}
        const auto size=file.tellg();
        if(size<0)throw std::runtime_error(error("size query failed",unsigned(errno)));
        bytes=uint64_t(size);file.seekg(0);
#endif
        if(!bytes||bytes>32u*1024*1024)
            throw std::runtime_error("Invalid HYPER music size "+std::to_string(bytes)+": "+error("size check",0));
        length=size_t(bytes);
    }
    size_t size()const override{return length;}
    size_t resident_bytes()const override{return cache.size();}
    void read(size_t offset,void *destination,size_t count)override{
        if(offset>length||count>length-offset)throw std::runtime_error("HYPER music read exceeds original stream");
        if(!count)return;
        if(offset+count>cache.size()){
            const size_t old=cache.size(),end=std::min(length,std::max(offset+count,old+16384));
            cache.resize(end);readNext(cache.data()+old,end-old);
        }
        std::memcpy(destination,cache.data()+offset,count);
    }
};
} // namespace alpha
