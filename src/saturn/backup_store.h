#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>

namespace alpha::saturn {
inline constexpr std::size_t backupBytes=65536;
using Backup=std::array<std::uint8_t,backupBytes>;
/* Only completed, stable images are committed. Both generations are checked
 * before replacement; a damaged existing file is never silently overwritten. */
class BackupStore {
    std::filesystem::path path_;
public:
    explicit BackupStore(std::filesystem::path path):path_(std::move(path)){}
    bool load(Backup&)const;
    void commit(const Backup&)const;
    const std::filesystem::path& path()const{return path_;}
};
class StableBackup {
    Backup saved_{},candidate_{};
    unsigned stable_=0;
    bool dirty_=false;
public:
    static constexpr unsigned settleFields=120;
    explicit StableBackup(const Backup& initial):saved_(initial),candidate_(initial){}
    bool observe(const Backup& image){
        if(image!=candidate_){candidate_=image;stable_=0;}
        else if(stable_<settleFields)++stable_;
        dirty_=candidate_!=saved_;
        return dirty_&&stable_==settleFields;
    }
    void committed(){saved_=candidate_;dirty_=false;}
    bool pending()const{return dirty_;}
    const Backup& image()const{return candidate_;}
};
}
