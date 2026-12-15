// Shared save metadata and one-time Upper owner-default migration. No IO.
#include "native_options/original_save.h"
#include <sodium.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace alpha::native_options;
static void need(bool b,const char*s){if(!b)throw std::runtime_error(s);}
static std::vector<uint8_t> read(const std::filesystem::path&p){std::ifstream f(p,std::ios::binary);need(bool(f),"Missing native factory source");return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char**argv)try{
 if(argc!=2||sodium_init()<0)return 2;
 const auto resident=read(std::filesystem::path(argv[1])/"cache/menu/native-options/resident.module");const std::vector<uint8_t> factory(resident.begin()+0xd010,resident.begin()+0x10010);
 const auto v1=encodeOriginalSave(factory);auto raw=decodeOriginalSaveDocument(v1);need(raw.image==factory&&!raw.policyFlags&&encodeOriginalSaveDocument(raw)==v1,"Legacy source image/format changed");
 for(unsigned value=0;value<256;++value){
  auto before=factory;before[0xf71]=value;before[0x34c]=uint8_t(value*7);before[0x1cbc]=uint8_t(value*13);
  auto doc=decodeOriginalSaveDocument(encodeOriginalSave(before));applyUpperDefaultPolicy(doc);
  auto expected=before;expected[0xf71]|=1;
  need(doc.image==expected&&doc.policyFlags==upperDefaultsApplied,"Upper migration changed another byte/flag");
  const auto v2=encodeOriginalSaveDocument(doc);need(v2.size()==v1.size()+4&&v2[8]==2,"Policy document format differs");
  need(decodeOriginalSave(v2)==expected&&decodeOriginalSaveDocument(v2)==doc,"Policy/legacy image decoding lost data");
  doc.image[0xf71]&=~1u;const auto explicitOff=doc;auto loaded=decodeOriginalSaveDocument(encodeOriginalSaveDocument(doc));applyUpperDefaultPolicy(loaded);
  need(loaded==explicitOff,"Upper default overwrote an explicit OFF choice");
  auto other=loaded;other.image[0x1cac]=(value%8);const auto fromOther=decodeOriginalSaveDocument(encodeOriginalSaveDocument(other));need(fromOther==other,"Another title lost Upper policy or bytes");
 }
 auto doc=raw;applyUpperDefaultPolicy(doc);const auto good=encodeOriginalSaveDocument(doc);unsigned rejected=0;
 for(unsigned kind=0;kind<12;++kind){auto bad=good;
  if(kind==0)bad.pop_back();if(kind==1)bad[0]^=1;if(kind==2)bad[8]=3;if(kind==3)bad[16]^=1;if(kind==4)bad.back()^=1;if(kind==5)bad[12]^=1;
  if(kind==6)bad[80]=2;if(kind==7)bad[84+0xf5c]=8;if(kind==8)bad[83]=128;if(kind==9)bad[9]=1;if(kind==10)bad.push_back(0);if(kind==11)bad[84+0xf64]=2;
  if(kind==6||kind==7||kind==8||kind==11)crypto_hash_sha256(bad.data()+48,bad.data()+80,bad.size()-80);
  bool caught=false;try{decodeOriginalSaveDocument(bad);}catch(const OriginalSaveFormatError&){caught=true;}need(caught,"Invalid policy document accepted");++rejected;
 }
 auto invalid=doc;invalid.policyFlags=2;const auto before=invalid;bool caught=false;try{applyUpperDefaultPolicy(invalid);}catch(const OriginalSaveFormatError&){caught=true;}need(caught&&invalid==before,"Rejected policy changed image");
 need(encodeOriginalSaveDocument(raw)==v1,"Version1 bytes no longer reproducible");
 std::cout<<"UPPER_SAVE_POLICY_PASS old_version1_bytes_exact=true version2_roundtrip=true default_cases=256 only_F71_bit0_changed=true explicit_OFF_preserved=true other_title_bytes_and_policy_preserved=true invalid_documents="<<rejected<<" invalid_policy_transactional=true file_IO=false frontend_cold_pending=true\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
