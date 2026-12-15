// Native 128-byte MIE EEPROM, atomically replaced after fixed-policy repair.
#pragma once
#include "jvs.h"
#include <atomic>
#include <cstdio>
#include <filesystem>
#include <fstream>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <io.h>
#else
#include <unistd.h>
#endif

namespace alpha::naomi {
inline void save_eeprom(const std::filesystem::path& path,Jvs& io) {
    io.enforce_free_play();
    if(!path.parent_path().empty())std::filesystem::create_directories(path.parent_path());
    static std::atomic<std::uint64_t> serial=0;
#ifdef _WIN32
    const auto process=GetCurrentProcessId();
#else
    const auto process=getpid();
#endif
    auto temporary=path;temporary+=".tmp."+std::to_string(process)+"."+std::to_string(serial.fetch_add(1));
#ifdef _WIN32
    FILE* stream=_wfopen(temporary.c_str(),L"wb");
#else
    FILE* stream=std::fopen(temporary.c_str(),"wb");
#endif
    if(!stream)throw std::runtime_error("cannot create NAOMI EEPROM save");
    bool ok=std::fwrite(io.eeprom.data(),1,io.eeprom.size(),stream)==io.eeprom.size();
    if(std::fflush(stream))ok=false;
#ifdef _WIN32
    if(ok&&_commit(_fileno(stream)))ok=false;
#else
    if(ok&&fsync(fileno(stream)))ok=false;
#endif
    if(std::fclose(stream))ok=false;
    std::error_code error;
    if(ok) {
#ifdef _WIN32
        ok=MoveFileExW(temporary.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
#else
        std::filesystem::rename(temporary,path,error);ok=!error;
#endif
    }
    if(!ok) {
        std::filesystem::remove(temporary,error);
        throw std::runtime_error("cannot commit NAOMI EEPROM save");
    }
}

inline void load_eeprom(const std::filesystem::path& path,
                        const std::array<std::uint8_t,128>& initial,Jvs& io) {
    auto bytes=initial;
    const bool exists=std::filesystem::exists(path);
    if(exists) {
        std::ifstream stream(path,std::ios::binary|std::ios::ate);
        if(!stream||stream.tellg()!=128)throw std::runtime_error("invalid NAOMI EEPROM save size");
        stream.seekg(0);stream.read(reinterpret_cast<char*>(bytes.data()),bytes.size());
        if(!stream)throw std::runtime_error("cannot read NAOMI EEPROM save");
    }
    io.eeprom=bytes;io.enforce_free_play();
    if(!exists||bytes!=io.eeprom)save_eeprom(path,io);
    io.on_eeprom_write=[path,&io]{save_eeprom(path,io);};
}
}
