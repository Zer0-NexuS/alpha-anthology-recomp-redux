// Title-bound native documents and disjoint writable paths; no filesystem IO.
#include "native_options/original_save.h"
#include "title_save_paths182.h"
#include <sodium.h>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace alpha::native_options;
static void need(bool b,const char*s){if(!b)throw std::runtime_error(s);}
static std::vector<uint8_t> read(const std::filesystem::path&p){std::ifstream f(p,std::ios::binary);need(bool(f),"Missing factory source");return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char**argv)try{
 if(argc!=2||sodium_init()<0)return 2;auto resident=read(std::filesystem::path(argv[1])/"cache/menu/native-options/resident.module");const std::vector<uint8_t> factory(resident.begin()+0xd010,resident.begin()+0x10010);unsigned rejected=0;
 auto rejects=[&](auto fn){try{fn();}catch(const OriginalSaveFormatError&){++rejected;return;}throw std::runtime_error("Cross-title or malformed document accepted");};
 for(auto owner:{OriginalSaveOwner::Alpha3,OriginalSaveOwner::Upper}){
  OriginalSaveDocument doc{factory,owner==OriginalSaveOwner::Upper?upperDefaultsApplied:0,owner};const auto raw=encodeOriginalSaveDocument(doc);
  need(raw[8]==3&&raw.size()==88+0x3000&&decodeOriginalSaveDocument(raw)==doc,"Owned document roundtrip differs");
  requireOriginalSaveOwner(decodeOriginalSaveDocument(raw),owner);
  rejects([&]{requireOriginalSaveOwner(decodeOriginalSaveDocument(raw),owner==OriginalSaveOwner::Upper?OriginalSaveOwner::Alpha3:OriginalSaveOwner::Upper);});
  rejects([&]{requireOriginalSaveOwner(decodeOriginalSaveDocument(raw),OriginalSaveOwner::Shared);});
  for(unsigned value:{0u,3u,0xffffffffu}){auto bad=raw;for(unsigned n=0;n<4;++n)bad[80+n]=value>>(8*n);crypto_hash_sha256(bad.data()+48,bad.data()+80,bad.size()-80);rejects([&]{decodeOriginalSaveDocument(bad);});}
 }
 OriginalSaveDocument a3{factory,0,OriginalSaveOwner::Alpha3};const auto before=a3;rejects([&]{applyUpperDefaultPolicy(a3);});need(a3==before,"Upper default changed Alpha3 owned save");a3.policyFlags=1;rejects([&]{encodeOriginalSaveDocument(a3);});
 for(unsigned policy:{0u,1u}){OriginalSaveDocument old{factory,policy};const auto raw=encodeOriginalSaveDocument(old);need(decodeOriginalSaveDocument(raw)==old,"Legacy shared image changed");rejects([&]{requireOriginalSaveOwner(decodeOriginalSaveDocument(raw),OriginalSaveOwner::Alpha3);});rejects([&]{requireOriginalSaveOwner(decodeOriginalSaveDocument(raw),OriginalSaveOwner::Upper);});}
 const std::filesystem::path root="private-preferences";unsigned paths=0;
 for(auto suffix:{".state","-records.dat","-options.ini"}){need(alpha::titleGameSavePath(root,"alpha3",suffix)!=alpha::titleGameSavePath(root,"upper",suffix),"Title game save paths alias");++paths;}
 need(alpha::titleNativeSavePath(root,"alpha3")!=alpha::titleNativeSavePath(root,"upper"),"Native paths alias");++paths;
 need(alpha::titlePresentationSavePath(root,"alpha3")!=alpha::titlePresentationSavePath(root,"upper"),"Presentation paths alias");++paths;
 need(alpha::titleControllerSavePath(root,"alpha3")!=alpha::titleControllerSavePath(root,"upper"),"Controller paths alias");++paths;
 need(alpha::titleSaveDirectory(root,"alpha3")==root/"alpha3"&&alpha::titleSaveDirectory(root,"upper")==root/"upper","Isolated title roots differ");
 need(alpha::titleNativeSavePath(root,"alpha") == root/"anthology-native-options.dat","Unrelated native legacy path changed");
 std::cout<<"ALPHA3_UPPER_OWNER_PASS owner_bound_version3=true cross_title_and_shared_misfile_rejected="<<rejected<<" Upper_default_cannot_modify_Alpha3=true disjoint_save_path_classes="<<paths<<" isolated_title_directories=true original_image_bytes_preserved=true old_version1_2_supported=true file_IO=false frontend_isolation_pending=true\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
