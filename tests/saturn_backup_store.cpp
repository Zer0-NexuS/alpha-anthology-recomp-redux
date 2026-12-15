#include "../src/saturn/backup_store.h"
#include <sodium.h>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace fs=std::filesystem;
using namespace alpha::saturn;
int main(int argc,char** argv){
    if(argc!=2||sodium_init()<0)return 2;
    const fs::path root=argv[1];fs::create_directories(root);unsigned checks=0;
    auto check=[&](bool ok){++checks;if(!ok)throw std::runtime_error("Backup check "+std::to_string(checks)+" failed");};
    try{
        Backup a{},b{},read{};for(unsigned i=0;i<a.size();++i){a[i]=std::uint8_t(i*31);b[i]=std::uint8_t(i*67+3);}
        const auto path=root/"saturn.bup";BackupStore store(path);
        check(!store.load(read));store.commit(a);check(store.load(read)&&read==a);
        store.commit(b);check(store.load(read)&&read==b);check(BackupStore(path.string()+".previous").load(read)&&read==a);
        store.commit(b);check(BackupStore(path.string()+".previous").load(read)&&read==a);
        {std::ofstream f(root/"saturn.bup.tmp.interrupted");f<<"partial";}check(store.load(read)&&read==b);
        const auto original=[&]{std::ifstream f(path,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{});}();
        for(auto offset:{0u,8u,12u,16u,48u,65583u}){
            auto bad=original;bad[offset]^=0x40;{std::ofstream f(path,std::ios::binary|std::ios::trunc);f.write(bad.data(),bad.size());}
            bool refused=false;try{store.load(read);}catch(const std::exception&){refused=true;}check(refused);
            refused=false;try{store.commit(a);}catch(const std::exception&){refused=true;}check(refused);
            std::ifstream f(path,std::ios::binary);check(std::string(std::istreambuf_iterator<char>(f),{})==bad);
            check(BackupStore(path.string()+".previous").load(read)&&read==a);
        }
        for(auto size:{0u,47u,65583u,65585u}){
            auto bad=original;bad.resize(size);{std::ofstream f(path,std::ios::binary|std::ios::trunc);f.write(bad.data(),bad.size());}
            bool refused=false;try{store.load(read);}catch(const std::exception&){refused=true;}check(refused);
        }
        StableBackup stable(a);check(!stable.pending());check(!stable.observe(b)&&stable.pending());
        for(unsigned i=0;i<StableBackup::settleFields-1;++i)check(!stable.observe(b));
        check(stable.observe(b)&&stable.image()==b);stable.committed();check(!stable.pending());
        check(!stable.observe(a));check(!stable.observe(b)&&!stable.pending());
        fs::create_directory(root/"blocked");std::ofstream(root/"blocked"/"child")<<"keep";
        bool refused=false;try{BackupStore(root/"blocked").commit(a);}catch(const std::exception&){refused=true;}
        check(refused&&fs::exists(root/"blocked"/"child"));
        std::cout<<"{\"passed\":true,\"checks\":"<<checks<<",\"bytes\":"<<backupBytes<<",\"checksum\":\"SHA-256\",\"stable_fields\":"<<StableBackup::settleFields<<",\"corrupt_save_preserved\":true,\"prior_generation_preserved\":true}\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
