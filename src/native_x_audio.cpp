#include "native_x_audio.h"
#include "native_audio_file.h"
// Pinned single-file decoder already retained with the original CHD toolchain.
#include "../third_party/libchdr/deps/zstd-1.5.7/zstddeclib.c"

namespace alpha {
namespace {
uint32_t le32(const uint8_t *p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
uint32_t crc32(const uint8_t *p,size_t size){uint32_t crc=~0u;for(size_t n=0;n<size;++n){crc^=p[n];for(unsigned b=0;b<8;++b)crc=(crc>>1)^(0xEDB88320u&uint32_t(-int(crc&1)));}return~crc;}
std::vector<uint8_t> bytes(const std::filesystem::path &path,size_t limit){
    FileAudioStream file(path);if(file.size()>limit)throw std::runtime_error("HYPER audio exceeds its declared limit");
    std::vector<uint8_t> result(file.size());file.read(0,result.data(),result.size());return result;
}
}
std::vector<uint8_t> ReadHyperAudio(const std::filesystem::path &path,size_t limit){
    if(path.extension()==".raw"&&path.filename().string().starts_with("X_")){
        auto compact=path;compact.replace_extension(".xsz");std::error_code error;
        if(std::filesystem::exists(compact,error)){
            auto input=bytes(compact,32*1024*1024);
            if(input.size()<16||std::memcmp(input.data(),"AXZSTD1\0",8))throw std::runtime_error("HYPER X audio header is invalid");
            const auto size=le32(input.data()+8),checksum=le32(input.data()+12);
            if(!size||size>limit||size>32*1024*1024||ZSTD_getFrameContentSize(input.data()+16,input.size()-16)!=size)
                throw std::runtime_error("HYPER X audio original size is invalid");
            std::vector<uint8_t> output(size);
            const size_t got=ZSTD_decompress(output.data(),output.size(),input.data()+16,input.size()-16);
            if(ZSTD_isError(got)||got!=size||crc32(output.data(),output.size())!=checksum)
                throw std::runtime_error("HYPER X audio decompression/checksum failed");
            return output;
        }
        if(error)throw std::runtime_error("HYPER X audio path query failed: "+error.message());
    }
    return bytes(path,limit);
}
}
