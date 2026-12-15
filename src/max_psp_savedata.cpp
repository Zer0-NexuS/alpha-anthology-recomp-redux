/* Native MAX savedata: opaque game payload, checked cold loads, atomic writes.
 * ABI offsets/lifecycle: PPSSPP Core/Dialog/SavedataParam.h and PSPDialog.h.
 * Files use a native checksummed container, not PSP encrypted-save format. */
#include "max_psp_firmware.h"
#include <psprecomp/hle.h>
#include <psprecomp/recomp_rt.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <limits>
#include <string>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#include <process.h>
#else
#include <unistd.h>
#endif

namespace {
namespace fs=std::filesystem;
constexpr uint32_t invalidStatus=0x80110001u,invalidAddress=0x80110002u,invalidSize=0x80110004u;
constexpr uint32_t noData=0x80110307u,broken=0x80110306u,loadParam=0x80110308u,access=0x80110305u;
constexpr uint32_t saveAccess=0x80110385u,saveParam=0x80110388u,sizesNoData=0x801103C7u;
constexpr uint32_t maxPayload=16u*1024*1024,metaSize=0x504,cluster=32768;
fs::path root;
uint32_t parameter,status;
bool initializeSeen,shutdownSeen;
bool attemptedLoad,missingLoadsOnly;
uint32_t crc(const uint8_t *p,size_t n){uint32_t v=~0u;for(size_t i=0;i<n;i++){v^=p[i];for(int b=0;b<8;b++)v=(v>>1)^(0xEDB88320u&-(v&1u));}return ~v;}
uint32_t read32(const uint8_t *p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
void write32(uint8_t *p,uint32_t v){for(int i=0;i<4;i++)p[i]=uint8_t(v>>(8*i));}
uint32_t bounded(uint64_t n){return uint32_t(std::min<uint64_t>(n,0x7FFFFFFF));}
uint32_t rounded(uint64_t n){return bounded((n+cluster-1)/cluster);}
std::string component(uint32_t address,unsigned n,bool empty=false){
    std::string s;bool terminated=false;
    for(unsigned i=0;i<n;i++){char c=char(psp_read8(address+i));if(!c){terminated=true;break;}
        if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'||c=='-'||c=='.'))throw loadParam;s+=c;}
    if(!terminated||(!empty&&s.empty())||s=="."||s=="..")throw loadParam;return s;
}
fs::path filePath(){return root/(component(parameter+0x3C,13)+component(parameter+0x4C,20,true))/component(parameter+0x64,13);}
uint32_t allocation(){
    uint32_t n=2; // directory and SFO records in the PSP's logical cluster model
    if(psp_read8(parameter+0x64))n+=rounded(uint64_t(psp_read32(parameter+0x7C))+16);
    for(uint32_t at=0x584;at<0x5C4;at+=16)n+=rounded(psp_read32(parameter+at+8));
    return n;
}
FILE *open(const fs::path &p,bool write){
#ifdef _WIN32
    return _wfopen(p.c_str(),write?L"wb":L"rb");
#else
    return std::fopen(p.c_str(),write?"wb":"rb");
#endif
}
struct Record {std::array<uint8_t,32> header{};std::vector<uint8_t> body;};
uint32_t loadRecord(const fs::path &path,Record &record){
    std::error_code ec;if(!fs::exists(path,ec))return ec?access:noData;
    uint64_t length=fs::file_size(path,ec);if(ec)return access;
    if(length<32+metaSize||length>32+metaSize+maxPayload)return broken;
    FILE *f=open(path,false);if(!f)return access;
    bool good=std::fread(record.header.data(),1,32,f)==32;
    uint32_t size=read32(record.header.data()+12);
    good=good&&!std::memcmp(record.header.data(),"AAMAXSV1",8)&&read32(record.header.data()+8)==1&&size<=maxPayload&&length==32+metaSize+size;
    if(good){record.body.resize(metaSize+size);good=std::fread(record.body.data(),1,record.body.size(),f)==record.body.size();}
    if(std::fclose(f))good=false;
    if(!good)return broken;
    if(crc(record.body.data(),metaSize)!=read32(record.header.data()+20)||crc(record.body.data()+metaSize,size)!=read32(record.header.data()+16))return broken;
    return 0;
}
uint32_t load(){
    Record r;uint32_t result=loadRecord(filePath(),r);if(result)return result;
    uint32_t size=read32(r.header.data()+12),at=psp_read32(parameter+0x74),capacity=psp_read32(parameter+0x78);
    if(size>capacity||!at||!psp_mem_ptr(at,size))return loadParam;
    psp_mem_write_block(at,r.body.data()+metaSize,size);psp_mem_write_block(parameter+0x80,r.body.data(),metaSize);
    psp_write32(parameter+0x7C,size);return 0;
}
uint32_t save(){
    uint32_t size=psp_read32(parameter+0x7C),at=psp_read32(parameter+0x74),capacity=psp_read32(parameter+0x78);
    if(size>maxPayload||size>capacity||!at||!psp_mem_ptr(at,size))return saveParam;
    fs::path path=filePath();std::error_code ec;fs::create_directories(path.parent_path(),ec);if(ec)return saveAccess;
    Record r;r.body.resize(metaSize+size);psp_mem_read_block(r.body.data(),parameter+0x80,metaSize);psp_mem_read_block(r.body.data()+metaSize,at,size);
    std::memcpy(r.header.data(),"AAMAXSV1",8);write32(r.header.data()+8,1);write32(r.header.data()+12,size);
    write32(r.header.data()+16,crc(r.body.data()+metaSize,size));write32(r.header.data()+20,crc(r.body.data(),metaSize));write32(r.header.data()+24,allocation());
#ifdef _WIN32
    auto temp=path;temp+=L".tmp-"+std::to_wstring(_getpid());
#else
    auto temp=path;temp+=".tmp-"+std::to_string(getpid());
#endif
    FILE *f=open(temp,true);if(!f)return saveAccess;
    bool good=std::fwrite(r.header.data(),1,32,f)==32&&std::fwrite(r.body.data(),1,r.body.size(),f)==r.body.size()&&!std::fflush(f);
#ifdef _WIN32
    if(good&&_commit(_fileno(f)))good=false;
#else
    if(good&&fsync(fileno(f)))good=false;
#endif
    if(std::fclose(f))good=false;
    if(good){
#ifdef _WIN32
        good=MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
#else
        fs::rename(temp,path,ec);good=!ec;
#endif
    }
    if(!good){fs::remove(temp,ec);return saveAccess;}return 0;
}
void sizeText(uint32_t address,uint64_t bytes){
    char text[8]{};if(bytes>=1024*1024*1024ull)std::snprintf(text,8,"%u GB",bounded(bytes/(1024*1024*1024ull)));
    else if(bytes>=1024*1024)std::snprintf(text,8,"%u MB",bounded(bytes/(1024*1024)));
    else std::snprintf(text,8,"%u KB",bounded(bytes/1024));psp_mem_write_block(address,text,8);
}
void usedInfo(uint32_t address,uint32_t count){
    psp_write32(address,count);psp_write32(address+4,bounded(uint64_t(count)*32));sizeText(address+8,uint64_t(count)*cluster);
    psp_write32(address+16,bounded(uint64_t(count)*32));sizeText(address+20,uint64_t(count)*cluster);
}
uint32_t sizes(){
    uint32_t free=psp_read32(parameter+0x5D0),data=psp_read32(parameter+0x5D4),utility=psp_read32(parameter+0x5D8);
    if((free&&!psp_mem_ptr(free,20))||(data&&!psp_mem_ptr(data,64))||(utility&&!psp_mem_ptr(utility,28)))return 0x801103C8u;
    if(free){auto space=fs::space(root);psp_write32(free,cluster);psp_write32(free+4,bounded(space.available/cluster));psp_write32(free+8,bounded(space.available/1024));sizeText(free+12,space.available);}
    uint32_t result=0;
    if(data){
        auto path=root/(component(data,13)+component(data+16,20,true));std::error_code ec;uint64_t count=0;
        if(!fs::is_directory(path,ec))result=sizesNoData;
        else for(const auto &entry:fs::directory_iterator(path))if(entry.is_regular_file()&&entry.path().filename().string().find(".tmp-")==std::string::npos){Record r;if(!loadRecord(entry.path(),r))count+=read32(r.header.data()+24);}
        usedInfo(data+36,bounded(count));
    }
    if(utility)usedInfo(utility,allocation());return result;
}
void init(){
    if(status){psp_ret(invalidStatus);return;}uint32_t at=psp_arg(0);
    if(!at||!psp_mem_ptr(at,4)){psp_ret(invalidAddress);return;}
    if(psp_read32(at)!=0x600){psp_ret(invalidSize);return;}
    if(!psp_mem_ptr(at,0x600)){psp_ret(invalidAddress);return;}
    uint32_t mode=psp_read32(at+0x30);
    if(mode!=0&&mode!=1&&mode!=8){psp_unimplemented(psp_cpu.r[PSP_REG_RA],"MAX savedata mode requires native implementation");return;}
    parameter=at;status=1;initializeSeen=shutdownSeen=false;
    std::fprintf(stderr,"MAX savedata begin mode=%u parameter=%08X\n",mode,at);psp_ret(0);
}
void getStatus(){
    if(status==1){if(initializeSeen)status=2;else initializeSeen=true;}
    if(status==4){if(shutdownSeen){status=0;parameter=0;}else shutdownSeen=true;}
    psp_ret(status);
}
void update(){
    if(status!=2){psp_ret(invalidStatus);return;}
    uint32_t mode=psp_read32(parameter+0x30),result;
    try{result=mode==0?load():mode==1?save():sizes();}
    catch(uint32_t error){result=mode==1?saveParam:mode==8?0x801103C8u:error;}
    catch(const fs::filesystem_error &){result=mode==1?saveAccess:access;}
    catch(const std::bad_alloc &){result=mode==1?saveAccess:access;}
    if(mode==0){attemptedLoad=true;missingLoadsOnly=missingLoadsOnly&&result==noData;}
    psp_write32(parameter+0x1C,result);status=3;
    std::fprintf(stderr,"MAX savedata end mode=%u result=%08X\n",mode,result);psp_ret(0);
}
void shutdown(){if(status!=3){psp_ret(invalidStatus);return;}status=4;shutdownSeen=false;psp_ret(0);}
}
extern "C" int alpha_max_savedata_mount(const char *ioRoot){
    try{root=fs::path(ioRoot)/"ms"/"PSP"/"SAVEDATA";fs::create_directories(root);parameter=status=0;initializeSeen=shutdownSeen=attemptedLoad=false;missingLoadsOnly=true;return 0;}catch(...){return -1;}
}
extern "C" int alpha_max_savedata_missing_only(void){return attemptedLoad&&missingLoadsOnly;}
extern "C" void alpha_max_savedata_register(void){
    psp_hle_register(0x50C4CD57u,"sceUtility","sceUtilitySavedataInitStart",init);
    psp_hle_register(0x8874DBE0u,"sceUtility","sceUtilitySavedataGetStatus",getStatus);
    psp_hle_register(0xD4B95FFBu,"sceUtility","sceUtilitySavedataUpdate",update);
    psp_hle_register(0x9790B33Cu,"sceUtility","sceUtilitySavedataShutdownStart",shutdown);
}
