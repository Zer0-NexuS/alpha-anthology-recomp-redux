#include "backup_store.h"
#include <sodium.h>
#include <atomic>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <vector>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif
namespace alpha::saturn {
namespace {
constexpr std::size_t headerBytes=48;
constexpr char magic[]="ASATBUP1";
std::vector<std::uint8_t> encode(const Backup& data){
    std::vector<std::uint8_t> file(headerBytes+data.size());
    std::memcpy(file.data(),magic,8);
    for(unsigned i=0;i<4;++i)file[8+i]=std::uint8_t(backupBytes>>(8*i));
    crypto_hash_sha256(file.data()+16,data.data(),data.size());
    std::memcpy(file.data()+headerBytes,data.data(),data.size());return file;
}
Backup decode(const std::filesystem::path& path){
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    if(!f||f.tellg()!=std::streamoff(headerBytes+backupBytes))throw std::runtime_error("Saturn save has an invalid size; the existing file was preserved");
    std::vector<std::uint8_t> bytes(headerBytes+backupBytes);f.seekg(0);f.read(reinterpret_cast<char*>(bytes.data()),bytes.size());
    const auto expectedSize=std::uint32_t(bytes[8])|(std::uint32_t(bytes[9])<<8)|(std::uint32_t(bytes[10])<<16)|(std::uint32_t(bytes[11])<<24);
    if(!f||std::memcmp(bytes.data(),magic,8)||expectedSize!=backupBytes||bytes[12]||bytes[13]||bytes[14]||bytes[15])throw std::runtime_error("Saturn save format is invalid; the existing file was preserved");
    Backup result;std::memcpy(result.data(),bytes.data()+headerBytes,result.size());
    std::array<std::uint8_t,32> hash{};crypto_hash_sha256(hash.data(),result.data(),result.size());
    if(sodium_memcmp(hash.data(),bytes.data()+16,hash.size()))throw std::runtime_error("Saturn save checksum failed; the existing file was preserved");
    return result;
}
void atomicReplace(const std::filesystem::path& path,std::span<const std::uint8_t> bytes){
    auto parent=path.parent_path();if(parent.empty())parent=".";
    std::filesystem::create_directories(parent);
    static std::atomic<std::uint64_t> sequence=0;
    auto temp=path;
#ifdef _WIN32
    const auto process=GetCurrentProcessId();
#else
    const auto process=getpid();
#endif
    temp+=".tmp."+std::to_string(process)+"."+std::to_string(sequence++);
    struct Cleanup{std::filesystem::path p;~Cleanup(){std::error_code ec;std::filesystem::remove(p,ec);}}cleanup{temp};
#ifdef _WIN32
    HANDLE file=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)throw std::runtime_error("Cannot create Saturn save temporary file");
    DWORD written=0;bool ok=WriteFile(file,bytes.data(),DWORD(bytes.size()),&written,nullptr)&&written==bytes.size()&&FlushFileBuffers(file);
    CloseHandle(file);
    if(!ok||!MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Cannot commit Saturn save; previous save was preserved");
#else
    int fd=open(temp.c_str(),O_WRONLY|O_CREAT|O_EXCL,0600);
    if(fd<0)throw std::runtime_error("Cannot create Saturn save temporary file");
    std::size_t done=0;bool ok=true;
    while(done<bytes.size()){auto n=write(fd,bytes.data()+done,bytes.size()-done);if(n<=0){ok=false;break;}done+=std::size_t(n);}
    if(ok&&fsync(fd))ok=false;
    if(close(fd))ok=false;
    if(!ok)throw std::runtime_error("Cannot flush Saturn save; previous save was preserved");
    std::filesystem::rename(temp,path);
    fd=open(parent.c_str(),O_RDONLY|O_DIRECTORY);if(fd<0)throw std::runtime_error("Cannot open Saturn save directory for synchronization");
    const auto synced=fsync(fd);close(fd);if(synced)throw std::runtime_error("Cannot synchronize Saturn save directory");
#endif
}
}
bool BackupStore::load(Backup& out)const{
    if(!std::filesystem::exists(path_))return false;
    out=decode(path_);return true;
}
void BackupStore::commit(const Backup& image)const{
    if(std::filesystem::exists(path_)){
        const auto old=decode(path_); // Validate before touching either generation.
        if(old==image)return;
        auto previous=path_;previous+=".previous";
        atomicReplace(previous,encode(old));
    }
    atomicReplace(path_,encode(image));
}
}
