// Exact uninterrupted-versus-restored original native task, inputs and effects.
#include "native_options/original_hyper.h"
#include <sodium.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <algorithm>
using namespace alpha::native_options;
using Bytes=std::vector<uint8_t>;
static Bytes read(const std::filesystem::path&p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error(p.string());return {std::istreambuf_iterator<char>(f),{}};}
static void need(bool ok,const char*why){if(!ok)throw std::runtime_error(why);}
struct Effects {
 std::vector<std::array<uint32_t,5>> calls;Bytes stored;
 void bind(OriginalGoldMenu& menu){
  menu.sound=[this](uint32_t s){calls.push_back({1,s,0,0,0});};
  menu.soundSettings=[this](uint32_t s,uint32_t a,uint32_t b){calls.push_back({2,s,a,b,0});};
  menu.soundTest=[this](int s){calls.push_back({3,uint32_t(s),0,0,0});};
  menu.vibration=[this](unsigned p,unsigned small,unsigned large,unsigned force){calls.push_back({4,p,small,large,force});};
  menu.storage=[this](bool loading,std::span<uint8_t> image){calls.push_back({5,unsigned(loading),0,0,0});if(loading)std::copy(stored.begin(),stored.end(),image.begin());else stored.assign(image.begin(),image.end());return true;};
 }
};
struct Input {uint16_t held=0,pulse=0,confirm=0,held2=0,pulse2=0,confirm2=0,raw=0,raw2=0;};
static void tick(OriginalGoldMenu&m,const Input&i={}){m.frame(i.held,i.pulse,i.confirm,i.held2,i.pulse2,i.confirm2,i.raw,i.raw2);}
static unsigned u32(const Bytes&b,size_t p){unsigned out=0;for(unsigned n=0;n<4;n++)out|=unsigned(b.at(p+n))<<(n*8);return out;}
static void put32(Bytes&b,size_t p,uint32_t v){for(unsigned n=0;n<4;n++)b.at(p+n)=v>>(n*8);}
static void seal(Bytes&b){put32(b,12,b.size()-80);crypto_hash_sha256(b.data()+48,b.data()+80,b.size()-80);}
int main(int argc,char**argv)try{
 if(argc!=3)return 2;const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
 const auto module=read(root/"cache/anthology/modules/X_0544.dec"),elf=read(root/"cache/anthology/system/SLUS_213.17"),resident=read(root/"cache/menu/native-options/resident.module");
 const auto frames=read(root/"cache/menu/native-options/hyper-frames.bin");
 const Bytes saved(resident.begin()+0xd010,resident.begin()+0x10010);unsigned comparisons=0,rejections=0,storageCalls=0;size_t largest=0;
 for(unsigned route=0;route<8;route++){
  OriginalGoldMenu running(module,elf,saved,resident,&hyperMenuDefinition(),frames);Effects uninterrupted;uninterrupted.stored=saved;uninterrupted.bind(running);running.enableAllOptions();
  for(unsigned n=0;n<30;n++)tick(running);
  for(unsigned n=0;n<route;n++){tick(running,{0,4});tick(running);}
  tick(running,{0,0,0x10});for(unsigned n=0;n<30;n++)tick(running);
  std::vector<Input> inputs(40);
  for(unsigned n=1;n<7;n++)inputs[n].held=inputs[n].held2=1;
  inputs[1].pulse=inputs[1].pulse2=1;inputs[8].pulse=inputs[8].pulse2=2;
  for(unsigned n=10;n<14;n++)inputs[n].raw=inputs[n].raw2=0x100;
  inputs[16].pulse=inputs[16].pulse2=4;
  inputs[20].confirm=inputs[20].confirm2=0x10;
  inputs[24].pulse=inputs[24].pulse2=8;inputs[28].pulse=inputs[28].pulse2=1;
  for(unsigned field=0;field<inputs.size();field++){
   const auto checkpoint=running.snapshot();largest=std::max(largest,checkpoint.size());
   OriginalGoldMenu restored(module,elf,saved,resident,&hyperMenuDefinition(),frames);Effects replay;replay.stored=uninterrupted.stored;replay.bind(restored);
   restored.restoreSnapshot(checkpoint);need(restored.snapshot()==checkpoint,"Native menu immediate exact restoration differs");
   uninterrupted.calls.clear();tick(running,inputs[field]);tick(restored,inputs[field]);
   need(running.snapshot()==restored.snapshot(),"Original native menu continuation differs after restore");
   need(uninterrupted.calls==replay.calls&&uninterrupted.stored==replay.stored,"Native menu restoration changed external service requests");
   for(auto& call:uninterrupted.calls)if(call[0]==5)storageCalls++;
   comparisons++;
  }
  std::cout<<"HYPER_MENU_STATE_ROUTE route="<<route<<" exact_field_comparisons=40 snapshot_bytes="<<running.snapshot().size()<<'\n';
  const auto checkpoint=running.snapshot();std::vector<Bytes> invalid;
  auto bad=checkpoint;bad.back()^=1;invalid.push_back(bad);
  bad=checkpoint;bad[16]^=1;invalid.push_back(bad);
  bad=checkpoint;put32(bad,8,2);invalid.push_back(bad);
  bad=checkpoint;put32(bad,80+672,0xdeadbeec);seal(bad);invalid.push_back(bad);
  bad=checkpoint;bad[80+676]^=1;seal(bad);invalid.push_back(bad);
  bad=checkpoint;bad.push_back(0);seal(bad);invalid.push_back(bad);
  constexpr size_t countAt=80+676+11+0x4000;const auto pages=u32(checkpoint,countAt);
  need(pages>=2,"Missing snapshot page coverage");
  bad=checkpoint;put32(bad,countAt+4+4100,u32(bad,countAt+4));seal(bad);invalid.push_back(bad);
  bool immutable=false,omitted=false,regionChecked=false;
  for(unsigned n=0;n<pages;n++){
   const size_t at=countAt+4+n*4100;const unsigned page=u32(checkpoint,at);
   if(page==0xb88000/4096){
    for(unsigned region:{1u,14u}){bad=checkpoint;bad[at+4+0x90]=region;bad[at+4+0x91]=0;seal(bad);invalid.push_back(bad);}
    regionChecked=true;
   }
   if(page==0x645000/4096){bad=checkpoint;bad[at+4]^=1;seal(bad);invalid.push_back(bad);immutable=true;}
   if(page==0x19d1000/4096){bad=checkpoint;bad.erase(bad.begin()+at,bad.begin()+at+4100);put32(bad,countAt,pages-1);seal(bad);invalid.push_back(bad);omitted=true;}
  }
  // Hyper's original first palette page need not be dirty in each route.
  // Check a checksum-valid source-code page mutation even when it must be
  // introduced as a new page, independently of that incidental dirty set.
  if(!immutable){
   bad=checkpoint;unsigned insertion=pages;bool existing=false;
   for(unsigned n=0;n<pages;n++){
    const size_t at=countAt+4+n*4100;const unsigned page=u32(checkpoint,at);
    if(page==0x214000/4096){bad[at+4]^=1;existing=true;break;}
    if(page>0x214000/4096){insertion=n;break;}
   }
   if(!existing){Bytes page(4100);put32(page,0,0x214000/4096);std::copy_n(module.begin()+0x214000-0x1f0000,4096,page.begin()+4);page[4]^=1;bad.insert(bad.begin()+countAt+4+insertion*4100,page.begin(),page.end());put32(bad,countAt,pages+1);}
   seal(bad);invalid.push_back(bad);immutable=true;
  }
  // The fixed source-coordinate bank is immutable, even when a malicious
  // checksum-valid snapshot introduces a new otherwise well-formed page.
  bad=checkpoint;unsigned insertion=pages;
  for(unsigned n=0;n<pages;n++)if(u32(checkpoint,countAt+4+n*4100)>0xc84000/4096){insertion=n;break;}
  Bytes page(4100);put32(page,0,0xc84000/4096);std::copy_n(frames.begin(),4096,page.begin()+4);page[4]^=1;
  bad.insert(bad.begin()+countAt+4+insertion*4100,page.begin(),page.end());put32(bad,countAt,pages+1);seal(bad);invalid.push_back(bad);
  // A checksum-valid page cannot change an immutable byte inside the
  // complete palette span; original imports only touch79*30specific bytes.
  bad=checkpoint;insertion=pages;bool paletteExisting=false;
  for(unsigned n=0;n<pages;n++){
   const size_t at=countAt+4+n*4100;const unsigned page=u32(checkpoint,at);
   if(page==0x645000/4096){bad[at+4+0x4e0]^=1;paletteExisting=true;break;}
   if(page>0x645000/4096){insertion=n;break;}
  }
  if(!paletteExisting){Bytes palettePage(4100);put32(palettePage,0,0x645000/4096);std::copy_n(module.begin()+0x645000-0x1f0000,4096,palettePage.begin()+4);palettePage[4+0x4e0]^=1;bad.insert(bad.begin()+countAt+4+insertion*4100,palettePage.begin(),palettePage.end());put32(bad,countAt,pages+1);}
  seal(bad);invalid.push_back(bad);
  need(immutable&&omitted&&regionChecked,("Snapshot mutation controls omitted required pages immutable="+std::to_string(immutable)+" omitted="+std::to_string(omitted)+" region="+std::to_string(regionChecked)).c_str());
  for(const auto& candidate:invalid){bool rejected=false;try{running.restoreSnapshot(candidate);}catch(const std::exception&){rejected=true;}need(rejected&&running.snapshot()==checkpoint,"Invalid original menu state was not rejected transactionally");rejections++;}
  if(route==6){std::ofstream f(out/"Extra_Menu_Snapshot.bin",std::ios::binary);f.write((const char*)checkpoint.data(),checkpoint.size());}
 }
 need(comparisons==320&&rejections==104&&storageCalls,"Incomplete native task/state coverage");
 std::cout<<"HYPER_MENU_STATE_PASS routes=8 exact_fields="<<comparisons<<" invalid_states_rejected="<<rejections<<" largest_snapshot_bytes="<<largest<<" source_identity_bound=true immutable_source_protected=true original_held_raw_edges=true service_requests_exact=true storage_calls="<<storageCalls<<" frontend_integration_pending=true\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
