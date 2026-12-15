#include "native_opus_stream.h"
#include "native_audio_file.h"
#include <array>
#include <limits>
#ifndef _WIN32
#include <dlfcn.h>
#endif

namespace alpha {
namespace {
uint32_t le32(const uint8_t *p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
uint32_t be32(const uint8_t *p){return(uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3];}
uint32_t crc32(const uint8_t *p,size_t size){uint32_t crc=~0u;for(size_t n=0;n<size;++n){crc^=p[n];for(unsigned b=0;b<8;++b)crc=(crc>>1)^(0xEDB88320u&uint32_t(-int(crc&1)));}return~crc;}

struct OpusApi {
#ifdef _WIN32
    HMODULE library=nullptr;
#else
    void *library=nullptr;
#endif
    using Create=void *(*)(int,int,int *);
    using Destroy=void (*)(void *);
    using Decode=int (*)(void *,const unsigned char *,int,int16_t *,int,int);
    Create create=nullptr;
    Destroy destroy=nullptr;
    Decode decode=nullptr;
    template<class T>T symbol(const char *name){
#ifdef _WIN32
        auto function=GetProcAddress(library,name);
#else
        auto function=dlsym(library,name);
#endif
        if(!function)throw std::runtime_error(std::string("HYPER Opus decoder missing API: ")+name);
        return reinterpret_cast<T>(function);
    }
    explicit OpusApi(const std::filesystem::path &directory){
#ifdef _WIN32
        auto path=std::filesystem::absolute(directory/"codecs/libopus-0.dll").lexically_normal().native();
        if(path.size()>=248&&path.rfind(L"\\\\?\\",0)!=0)
            path=path.rfind(L"\\\\",0)==0?L"\\\\?\\UNC\\"+path.substr(2):L"\\\\?\\"+path;
        library=LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!library)throw std::runtime_error("HYPER Opus decoder load failed (Windows error "+std::to_string(GetLastError())+")");
#else
        (void)directory;library=dlopen("libopus.so.0",RTLD_NOW|RTLD_LOCAL);
        if(!library)throw std::runtime_error(std::string("HYPER Opus decoder load failed: ")+dlerror());
#endif
        try{create=symbol<Create>("opus_decoder_create");destroy=symbol<Destroy>("opus_decoder_destroy");decode=symbol<Decode>("opus_decode");}
        catch(...){close();throw;}
    }
    void close(){if(!library)return;
#ifdef _WIN32
        FreeLibrary(library);
#else
        dlclose(library);
#endif
        library=nullptr;
    }
    ~OpusApi(){close();}
};

class OpusMusicStream final : public MusicPcmStream {
    std::shared_ptr<FileAudioStream> source;
    std::array<uint8_t,64> timing{};
    std::vector<uint32_t> packetSizes;
    std::shared_ptr<OpusApi> api;
    struct Destroy {OpusApi::Destroy fn=nullptr;void operator()(void *p)const{if(p&&fn)fn(p);}};
    std::unique_ptr<void,Destroy> decoder;
    size_t virtualSize=0,packetOffset=0,nextPacket=0;
    uint32_t sourceRate=0,sourceFrames=0,validFrames=0,skip=0;
    std::vector<int16_t> decoded;
    std::array<int16_t,2> interpolated{};
    void ensure(size_t frame){
        if(frame>=validFrames)throw std::runtime_error("HYPER Opus PCM read exceeds original duration");
        while(decoded.size()/2<=frame){
            if(nextPacket>=packetSizes.size())throw std::runtime_error("HYPER Opus audio ended early");
            const auto bytes=packetSizes[nextPacket++];std::vector<uint8_t> packet(bytes);
            source->read(packetOffset,packet.data(),packet.size());packetOffset+=bytes;
            std::array<int16_t,5760*2> block;
            int count=api->decode(decoder.get(),packet.data(),int(bytes),block.data(),5760,0);
            if(count<=0)throw std::runtime_error("HYPER Opus packet decode failed: "+std::to_string(count));
            const unsigned drop=std::min(skip,unsigned(count));skip-=drop;
            const size_t take=std::min(size_t(count)-drop,size_t(validFrames)-decoded.size()/2);
            decoded.insert(decoded.end(),block.data()+drop*2,block.data()+(drop+take)*2);
        }
    }
public:
    explicit OpusMusicStream(const std::filesystem::path &path)
        :source(std::make_shared<FileAudioStream>(path)),decoder(nullptr,Destroy{}){
        std::array<uint8_t,128> head{};
        source->read(0,head.data(),head.size());
        if(std::memcmp(head.data(),"AOPUS01\0",8)||le32(head.data()+8)!=1||le32(head.data()+12)!=2||
           le32(head.data()+48)||le32(head.data()+52)||crc32(head.data(),120)!=le32(head.data()+120))
            throw std::runtime_error("HYPER Opus header is invalid or not stereo");
        sourceRate=le32(head.data()+16);sourceFrames=le32(head.data()+20);
        skip=le32(head.data()+24);validFrames=le32(head.data()+28);
        const auto count=le32(head.data()+32),originalBytes=le32(head.data()+36),payloadBytes=le32(head.data()+44);
        std::copy_n(head.data()+56,64,timing.begin());
        if(!sourceRate||sourceRate>96000||!sourceFrames||sourceFrames>48000*600||!validFrames||skip>5760||
           !count||count>30001||originalBytes>32*1024*1024||timing[0]!=0x80||timing[1]||timing[4]!=3||
           timing[5]!=18||timing[6]!=4||!timing[7]||timing[7]>2||be32(timing.data()+8)!=sourceRate||
           be32(timing.data()+12)!=sourceFrames||
           uint64_t(validFrames)>uint64_t(sourceFrames)*48000/sourceRate+1||
           uint64_t(validFrames)+1<uint64_t(sourceFrames)*48000/sourceRate)
            throw std::runtime_error("HYPER Opus original timing is invalid");
        const size_t tableBytes=size_t(count)*4;
        if(128+tableBytes>source->size()||payloadBytes!=source->size()-128-tableBytes)
            throw std::runtime_error("HYPER Opus packet directory is incomplete");
        std::vector<uint8_t> table(tableBytes);source->read(128,table.data(),table.size());
        if(crc32(table.data(),table.size())!=le32(head.data()+124))throw std::runtime_error("HYPER Opus packet directory checksum differs");
        uint64_t total=0;for(unsigned i=0;i<count;++i){auto bytes=le32(table.data()+i*4);if(!bytes||bytes>65536)throw std::runtime_error("HYPER Opus packet size is invalid");packetSizes.push_back(bytes);total+=bytes;}
        if(total!=payloadBytes)throw std::runtime_error("HYPER Opus packet bytes differ");
        packetOffset=128+tableBytes;
        // Preserve source sample positions and loop markers. Every delivered
        // Y stream is stereo, including sources that originally had one channel.
        timing[7]=2;
        virtualSize=std::max(size_t(originalBytes),size_t((timing[2]<<8)|timing[3])+4+size_t((sourceFrames+31)/32)*36);
        api=std::make_shared<OpusApi>(path.parent_path());int error=0;
        decoder=std::unique_ptr<void,Destroy>(api->create(48000,2,&error),Destroy{api->destroy});
        if(!decoder||error)throw std::runtime_error("HYPER Opus decoder initialization failed: "+std::to_string(error));
    }
    size_t size()const override{return virtualSize;}
    size_t resident_bytes()const override{return source->resident_bytes()+decoded.size()*2+packetSizes.size()*4;}
    void read(size_t offset,void *destination,size_t count)override{
        if(offset>timing.size()||count>timing.size()-offset)throw std::runtime_error("HYPER compact music exposes timing through PCM interface");
        if(count)std::memcpy(destination,timing.data()+offset,count);
    }
    const int16_t *pcmFrame(size_t frame)override{
        if(frame>=sourceFrames)throw std::runtime_error("HYPER Opus original PCM frame exceeds duration");
        const uint64_t phase=uint64_t(frame)*48000;const size_t first=phase/sourceRate;
        const size_t second=std::min(first+1,size_t(validFrames)-1);ensure(second);
        if(sourceRate==48000)return decoded.data()+first*2;
        const int64_t fraction=phase%sourceRate;
        for(unsigned c=0;c<2;++c)interpolated[c]=int16_t((int64_t(decoded[first*2+c])*(sourceRate-fraction)+int64_t(decoded[second*2+c])*fraction)/sourceRate);
        return interpolated.data();
    }
};
}

std::shared_ptr<NativeAudioStream> OpenHyperMusic(const std::filesystem::path &original){
    auto compact=original;compact.replace_extension(".aop");std::error_code error;
    if(std::filesystem::exists(compact,error))return std::make_shared<OpusMusicStream>(compact);
    if(error)throw std::runtime_error("HYPER compact music path query failed: "+error.message());
    return std::make_shared<FileAudioStream>(original);
}
}
