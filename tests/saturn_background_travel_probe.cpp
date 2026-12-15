// Command-side acceptance only: no GPU image or FPS claim is made by this test.
#include "gpu_capture.h"
#include "gpu_frame.h"
#include "presentation_window.h"
extern "C" {
#include "runtime_diagnostics.h"
#include "disc.h"
#include "../tools/saturn_state_digest.h"
#ifdef ALPHA_SATURN_MEDNAFEN
#include "mednafen_cpu.h"
#endif
}
#include <sodium.h>
#include <fstream>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include <vector>
#include <chrono>
#include <filesystem>
#include <memory>
#include <string_view>
#if defined(__linux__)
extern "C" void moncontrol(int);
#endif
#ifdef ALPHA_DEVELOPER_GRAPHICS_REFERENCE
#include "saturn_developer_graphics.h"
#endif
static uint64_t targetStart=0;
static uint64_t transitionCaptureField=0;
static bool selectedCapture(uint64_t field){
 if(field==transitionCaptureField&&field)return true;
 if(targetStart&&field>=targetStart&&field<targetStart+800&&((field-targetStart)%20u)==0)return true;
 if(auto *list=std::getenv("ALPHA_RENDER_FIELDS")){
  for(const char *p=list;*p;){char *end;auto n=std::strtoull(p,&end,10);if(end==p)break;if(n==field)return true;p=*end==','?end+1:end;}
  return false;
 }
 return field==300||field==600||field==900||field==1800||field==3000;
}
static void musicTrace(const saturn *s){
 if(!std::getenv("ALPHA_MUSIC_TRACE"))return;
 static uint32_t previousStart=UINT32_MAX;static const iso_entry *music=nullptr;static uint64_t lastField=UINT64_MAX;static bool audible=false;
 const auto& cd=s->cd;const auto *fs=static_cast<const iso_fs*>(cd.iso);
 if(cd.playing&&!cd.cdda_play&&fs&&cd.fad>=150u){
  for(int i=0;i<fs->nentries;++i){const auto& e=fs->entries[i];if(std::strstr(e.path,".MUS")&&cd.fad-150u>=e.lba&&cd.fad-150u<e.lba+(e.size+2047u)/2048u){
   if(previousStart!=e.lba){previousStart=e.lba;music=&e;audible=false;std::fprintf(stderr,"MUSIC_STREAM_OBSERVED field=%llu file=%s offset_sectors=%u read_speed=%u\n",(unsigned long long)s->frames,music->path,cd.fad-150u-music->lba,cd.read_speed);}break;
  }}
 }
 if(music&&!audible&&s->scsp_slot[14].active&&s->scsp_slot[15].active&&(s->scsp_slot[14].output||s->scsp_slot[15].output)){audible=true;std::fprintf(stderr,"MUSIC_MIXER_FIRST_OUTPUT field=%llu file=%s outputs=%d,%d host_device_not_measured=true\n",(unsigned long long)s->frames,music->path,s->scsp_slot[14].output,s->scsp_slot[15].output);}
 if(music&&s->frames!=lastField&&s->frames%60u==0){lastField=s->frames;
  std::fprintf(stderr,"MUSIC_PROGRESS field=%llu file=%s fad=%u playing=%u phase=%u/%u/%u slots=",(unsigned long long)s->frames,music->path,cd.fad,unsigned(cd.playing),unsigned(s->wram_h[0x5da79]),unsigned(s->wram_h[0x5da7d]),unsigned(s->wram_h[0x5da81]));
  for(unsigned i=0;i<32;++i)if(s->scsp_slot[i].active)std::fprintf(stderr,"%u:%x,",i,s->scsp_slot[i].sa);std::fputc('\n',stderr);
  if(std::strstr(music->path,"/Z15"))for(unsigned i:{14u,15u}){
   const auto &slot=s->scsp_slot[i];const auto *regs=s->scsp_reg+i*16;
   std::fprintf(stderr,"GEN_STREAM_SLOT field=%llu slot=%u active=%u env=%u env_phase=%u pos=%u output=%d regs=",(unsigned long long)s->frames,i,unsigned(slot.active),slot.env,unsigned(slot.phase),slot.pos,slot.output);
   for(unsigned n=0;n<16;++n)std::fprintf(stderr,"%04x,",regs[n]);std::fputc('\n',stderr);
   if(auto *dir=std::getenv("ALPHA_SCSP_CAPTURE"))if(i==14&&s->frames>=2940&&s->frames<=3660){
    std::filesystem::create_directories(dir);std::ofstream out(std::filesystem::path(dir)/("field-"+std::to_string(s->frames)+".scsp"),std::ios::binary);
    out.write("ASCSP001",8);out.write(reinterpret_cast<const char*>(s->scsp_reg),sizeof(s->scsp_reg));out.write(reinterpret_cast<const char*>(s->sound_ram),SOUND_RAM_SZ);
   }
  }
 }
}
struct Stream {
#ifdef ALPHA_DEVELOPER_GRAPHICS_REFERENCE
 DeveloperGraphics graphics;
#endif
 unsigned submissions=0,presentations=0,readbacks=0;uint64_t ops=0,material=0,maxOps=0;bool unsupported=false;
 unsigned superParts[2]{};int superMin[2]{99999,99999},superMax[2]{-99999,-99999};unsigned introFrames=0;std::vector<std::pair<uint64_t,bool>> scenes;
 std::array<unsigned,8> layoutCounts{};
 static int dispatch(void *u,void *p){auto& t=*static_cast<Stream*>(u);auto& f=*static_cast<alpha::saturn::GpuFrame*>(p);++t.submissions;if(f.present)++t.presentations;uint64_t count=0;
  if(std::getenv("ALPHA_TRANSITION_CAPTURE")&&f.present&&f.field>2500&&f.field%12u==0){
   unsigned cells=0,flats=0;for(const auto& b:f.batches)for(const auto& op:b.source){
    cells+=op.kind==SATURN_VK_VDP1_QUAD&&op.textured&&op.tw==16&&op.th==16&&op.colr==0x1e0u&&op.pmod==0x880u;
    flats+=op.kind==SATURN_VK_VDP1_QUAD&&!op.textured&&op.colr==0x1efu&&op.pmod==0xc0u;
   }
   const bool postwin=(f.sceneKey&0xffffff00u)==0x01020400u&&(f.sceneKey&255u)>=5u;
   static unsigned captures=0;if((cells>=64||flats>=2||postwin)&&captures<64){transitionCaptureField=f.field;++captures;std::fprintf(stderr,"DEV_TRANSITION_CAPTURE field=%llu scene_key=%08x cells=%u flats=%u health_assists=true\n",(unsigned long long)f.field,f.sceneKey,cells,flats);}
  }
#ifdef ALPHA_DEVELOPER_GRAPHICS_REFERENCE
  t.graphics.accept(f);if(f.present&&selectedCapture(f.field))if(auto *dir=std::getenv("ALPHA_LIVE_GRAPHICS_REFERENCE")){std::filesystem::create_directories(dir);t.graphics.save(f,std::filesystem::path(dir)/("field-"+std::to_string(f.field)+".live-frame"));}
#endif
  if((f.present||std::getenv("ALPHA_VALIDATE_HIDDEN_WINDOW"))&&std::getenv("ALPHA_VALIDATE_PRESENTATION_WINDOW"))try{(void)alpha::saturn::presentationWindow(f.width,f.height,f.params[788]!=0,f.params[784],f.params[785],f.params[786],f.params[787]);}catch(const std::exception& e){std::fprintf(stderr,"PRESENTATION_WINDOW_REJECT field=%llu canvas=%ux%u source_origin=%d,%d source_size=%ux%u intro=%u fit=%u error=%s\n",(unsigned long long)f.field,f.width,f.height,int32_t(f.params[784]),int32_t(f.params[785]),f.params[786],f.params[787],f.params[788],f.params[790],e.what());return 0;}
  if(f.present&&selectedCapture(f.field))if(auto *dir=std::getenv("ALPHA_VDP2_CAPTURE")){
   std::filesystem::create_directories(dir);std::ofstream out(std::filesystem::path(dir)/("field-"+std::to_string(f.field)+".v2"),std::ios::binary);
   out.write("AV2SNAP1",8);out.write(reinterpret_cast<const char*>(f.params.data()),sizeof(f.params));out.write(reinterpret_cast<const char*>(f.backgrounds.data()),f.backgrounds.size());out.write(reinterpret_cast<const char*>(f.palette.data()),f.palette.size());if(!out)throw std::runtime_error("Cannot capture developer background inputs");
  }
  if(selectedCapture(f.field))if(auto *dir=std::getenv("ALPHA_GPU_OPS")){
   std::filesystem::create_directories(dir);std::ofstream out(std::filesystem::path(dir)/("field-"+std::to_string(f.field)+".ops.json"));out<<"{\"field\":"<<f.field<<",\"width\":"<<f.width<<",\"presented\":"<<(f.present?"true":"false")<<",\"display_bank\":"<<f.params[258]<<",\"native\":[";bool first=true;
   for(const auto& batch:f.batches)for(const auto& op:batch.native){if(!first)out<<',';first=false;out<<"{\"kind\":"<<op.kind<<",\"target\":"<<op.target<<",\"role\":"<<((op.flip>>20)&15u)<<",\"chr\":"<<op.chr<<",\"size\":["<<op.tw<<','<<op.th<<"],\"pmod\":"<<op.pmod<<",\"colr\":"<<op.colr<<",\"system_clip\":["<<op.sys_x1<<','<<op.sys_y1<<"],\"user_clip\":["<<op.usr_x0<<','<<op.usr_y0<<','<<op.usr_x1<<','<<op.usr_y1<<"],\"xy\":[";for(unsigned n=0;n<8;++n){if(n)out<<',';out<<op.xy[n];}out<<"]}";}out<<"]}\n";
  }
  if(f.present){bool intro=f.params[788]!=0;if(intro)++t.introFrames;if(t.scenes.empty()||t.scenes.back().second!=intro)t.scenes.push_back({f.field,intro});if(f.params[789]<t.layoutCounts.size())++t.layoutCounts[f.params[789]];}
  for(const auto& b:f.batches){count+=b.source.size();for(const auto& patch:b.material)t.material+=patch.bytes.size();for(const auto& op:b.native){unsigned role=(op.flip>>20)&15u;if(role==10||role==11){unsigned side=role-10;++t.superParts[side];for(unsigned n=0;n<8;n+=2){t.superMin[side]=std::min(t.superMin[side],op.xy[n]);t.superMax[side]=std::max(t.superMax[side],op.xy[n]);}}}}t.ops+=count;t.maxOps=std::max(t.maxOps,count);
  if(auto *path=std::getenv("ALPHA_FRAME_STREAM_TRACE"))if(f.field>=1200&&f.field<=1700){
   static std::ofstream out(path);crypto_hash_sha256_state h;crypto_hash_sha256_init(&h);
   unsigned nativeCount=0;for(const auto& b:f.batches){nativeCount+=b.native.size();crypto_hash_sha256_update(&h,reinterpret_cast<const unsigned char*>(b.native.data()),b.native.size()*sizeof(saturn_vk_vdp1_op));}
   unsigned char hash[32];char commands[65],background[65],parameters[65];crypto_hash_sha256_final(&h,hash);sodium_bin2hex(commands,sizeof(commands),hash,32);
   crypto_hash_sha256(hash,f.backgrounds.data(),f.backgrounds.size());sodium_bin2hex(background,sizeof(background),hash,32);
   crypto_hash_sha256(hash,reinterpret_cast<const unsigned char*>(f.params.data()),sizeof(f.params));sodium_bin2hex(parameters,sizeof(parameters),hash,32);
   out<<f.field<<','<<f.present<<','<<count<<','<<nativeCount<<','<<f.batches.size()<<','<<commands<<','<<background<<','<<parameters<<'\n';
  }
  if(f.readback){++t.readbacks;t.unsupported=true;return 0;}return 1;
 }
};
int main(int argc,char **argv){
#if defined(__linux__)
 if(std::getenv("ALPHA_PROFILE_MAP_ONLY"))moncontrol(0);
#endif
 if(argc!=4||sodium_init()<0)return 2;struct Input{uint64_t cycles;unsigned p1,p2;};std::vector<Input> events;Input in;std::ifstream inputs(argv[2]);while(inputs>>std::dec>>in.cycles>>std::hex>>in.p1>>in.p2)events.push_back(in);
 unsigned canvasWidth=512;if(auto *width=std::getenv("ALPHA_CANVAS_WIDTH"))canvasWidth=unsigned(std::strtoul(width,nullptr,10));if(canvasWidth!=384&&canvasWidth!=512)return 2;
 alpha_saturn_runtime_options options{};options.translation_path=std::getenv("ALPHA_TRANSLATION_PACK");options.translation_verification_cache=std::getenv("ALPHA_TRANSLATION_CACHE");
 char error[256];auto *r=alpha_saturn_create_with_options(argv[1],nullptr,&options,error,sizeof(error));if(!r){std::fprintf(stderr,"%s\n",error);return 1;}Stream stream;bool ok=alpha_saturn_screen(r,canvasWidth);
 const char* audioMode=std::getenv("ALPHA_SATURN_AUDIO_TIMELINE");
 const bool pacedAudio=audioMode&&std::string_view(audioMode)=="paced";
 if(audioMode&&std::string_view(audioMode)=="retail")ok=ok&&alpha_saturn_diagnostic_hide_loading(r,0);
 std::ofstream audioTimeline;
 if(const char* path=std::getenv("ALPHA_AUDIO_FIELD_TIMELINE")){
  audioTimeline.open(path);if(!audioTimeline)return 2;
  audioTimeline<<"field,scene,visible,accumulated_frames,pad1,pad2,audible_frames,active_voices\n";
 }
 if(auto *path=std::getenv("ALPHA_DISC_MANIFEST")){
  const auto *s=static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r));const auto *fs=static_cast<const iso_fs*>(s->cd.iso);
  if(!fs)throw std::runtime_error("Original ISO index is unavailable");
  std::ofstream out(path);for(int i=0;i<fs->nentries;++i)if(!fs->entries[i].is_dir)out<<fs->entries[i].lba+150<<' '<<fs->entries[i].size<<' '<<fs->entries[i].path<<'\n';
 }

#ifdef ALPHA_SATURN_D3D11
 ok=ok&&alpha_saturn_gpu_configure(r,&stream,Stream::dispatch);
#endif
 if(std::getenv("ALPHA_ABI_TRACE")){
  auto *s=const_cast<saturn*>(static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r)));
  std::fprintf(stderr,"ABI_START hle=%u system334=%08x pc=%08x\n",unsigned(s->hle_active),bus_r32(s,0x06000334u),s->master.pc);
 }
 alpha_saturn_status status{};unsigned next=0,p1=0,p2=0;auto stop=std::strtoull(argv[3],nullptr,0);std::int16_t audio[4096];uint64_t audioFrames=0;crypto_hash_sha256_state sound;crypto_hash_sha256_init(&sound);auto begin=std::chrono::steady_clock::now();std::ofstream trace;if(auto *path=std::getenv("ALPHA_FLOW_TRACE"))trace.open(path);std::ofstream soundDump;if(auto *path=std::getenv("ALPHA_AUDIO_TRACE"))soundDump.open(path,std::ios::binary);
 std::ofstream fieldTiming;if(auto *path=std::getenv("ALPHA_FIELD_TIMING")){fieldTiming.open(path);fieldTiming<<"field,phase,subphase,mode,execution_ns,presentation_ns,audio_ns\n";}
 const char *midpointArgument=std::getenv("ALPHA_DEV_ACTOR_MIDPOINT");
 const int midpoint=midpointArgument?std::stoi(midpointArgument):-1;
 if(midpointArgument&&(midpoint<256||midpoint>640))throw std::runtime_error("Invalid stage audit midpoint");
 int centerAdjustment=0;
 while(ok&&status.machine_cycles<stop){while(next<events.size()&&events[next].cycles<=status.machine_cycles){p1=events[next].p1;p2=events[next].p2;++next;}
 if(std::getenv("ALPHA_MODE_CYCLE")){if(status.fields==2400)ok=ok&&alpha_saturn_screen(r,384);if(status.fields==2500)ok=ok&&alpha_saturn_screen(r,512);}
 unsigned pad1=p1,pad2=p2;
 if(midpoint>=0&&status.fields>=2600){
  auto *s=const_cast<saturn*>(static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r)));
  if(s->wram_h[0x5da79]==2&&s->wram_h[0x5da7d]==3&&s->wram_h[0x5da81]==3){
   if(status.fields==2656||status.fields==2680){
    const uint32_t camera=bus_r32(s,0x06051854u)&0x07ffffffu;
    if(camera>=0x06000000u&&camera<=0x060fff80u)
     centerAdjustment+=std::clamp(midpoint-int16_t(bus_r16(s,camera+0x10u)),-8,8);
   }
   // Move the two fighters apart within the original battle. Retail camera
   // tracking and the original parallax routines still place the scenery.
   const int center=midpoint+centerAdjustment;
   for(const auto [address,x]:{std::pair{0x0605dbf4u,center+64},std::pair{0x0605dffcu,center+320}}){
    const int current=int16_t(bus_r16(s,address));
    bus_w16(s,address,uint16_t(current+std::clamp(x-current,-8,8)));
   }
   pad1=pad2=0;
  }
 }
 if(auto *gate=std::getenv("ALPHA_BATTLE_ONLY_AFTER"))if(status.fields>=std::strtoull(gate,nullptr,10)){
  const auto *machine=static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r));
  if(machine->wram_h[0x5da79]!=2||machine->wram_h[0x5da7d]!=3||machine->wram_h[0x5da81]!=3)pad1=pad2=0;
 }
 // Test-only route acceleration: original hits/KO and scene transitions
 // still execute. Health assists are logged and never linked into the player.
 if(std::getenv("ALPHA_DEV_ARCADE_PROGRESS")&&status.fields>=2400){
  auto *s=const_cast<saturn*>(static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r)));
  if(s->wram_h[0x5da79]==2&&s->wram_h[0x5da7d]==3&&s->wram_h[0x5da81]==3){
   s->wram_h[0x5dbe4+0x60]=0;s->wram_h[0x5dbe4+0x61]=144;
   if(s->wram_h[0x5dfec+0x60]||s->wram_h[0x5dfec+0x61]>1){s->wram_h[0x5dfec+0x60]=0;s->wram_h[0x5dfec+0x61]=1;}
   auto word=[&](unsigned at){return int16_t((unsigned(s->wram_h[at])<<8)|s->wram_h[at+1]);};
   pad1=(word(0x5dbe4+16)<word(0x5dfec+16)?128:64)|(status.fields%24<8?4:0);pad2=0;
  }else {pad1=status.fields%30<2?4:0;pad2=0;}
 }
 // Private stage selection keeps the original file lookup, register setup,
 // palette loading and stage code together. Resource redirection below is
 // retained only to reproduce the rejected diagnostic setup.
 if(auto *target=std::getenv("ALPHA_DEV_STAGE_NUMBER"))if(status.fields>=1500){
  auto *s=const_cast<saturn*>(static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r)));
  unsigned stage=std::strtoul(target,nullptr,16);
  if(stage>0x2du)throw std::runtime_error("Private stage number outside game table");
  s->wram_h[0x5da95]=stage;
 }
 // Private original-resource trial. GFS has copied the original directory
 // into guest work RAM before selection; route its two data descriptors,
 // preserving every filename, then let the original loader and stage run.
 if(auto *target=std::getenv("ALPHA_DEV_STAGE_REDIRECT"))if(status.fields>=0){
  static bool routed=false;if(!routed){
   unsigned stage=std::strtoul(target,nullptr,16);if(stage>0x25u)throw std::runtime_error("Private stage choice outside original files");
   auto *s=const_cast<saturn*>(static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r)));const auto *fs=static_cast<const iso_fs*>(s->cd.iso);
   for(const char *suffix:{".PAC",".Z"}){
    char original[32],desired[32];std::snprintf(original,sizeof(original),"/STG00%s",suffix);std::snprintf(desired,sizeof(desired),"/STG%02X%s",stage,suffix);
    const iso_entry *src=nullptr,*dst=nullptr;for(int i=0;i<fs->nentries;++i){if(!std::strcmp(fs->entries[i].path,original))src=&fs->entries[i];if(!std::strcmp(fs->entries[i].path,desired))dst=&fs->entries[i];}if(!src||!dst)throw std::runtime_error("Missing original stage resource");
    unsigned char before[8],after[8];for(unsigned n=0;n<4;++n){before[n]=(src->lba+150)>>(24-8*n);after[n]=(dst->lba+150)>>(24-8*n);before[n+4]=src->size>>(24-8*n);after[n+4]=dst->size>>(24-8*n);}
    unsigned changed=0;for(auto*ram:{s->wram_h,s->wram_l})for(unsigned at=0;at+8<=0x100000;at+=4)if(!std::memcmp(ram+at,before,8)){std::memcpy(ram+at,after,8);++changed;}
    if(changed)std::fprintf(stderr,"DEV_GFS_STAGE_RESOURCE field=%llu requested=%s original=%s descriptors=%u\n",(unsigned long long)status.fields,original,desired,changed);
   }
   std::memset(s->master.cache_valid,0,sizeof(s->master.cache_valid));std::memset(s->slave.cache_valid,0,sizeof(s->slave.cache_valid));
   char file[64];std::snprintf(file,sizeof(file),"cache/saturn/zero3/STG%02X.Z",stage);std::array<char,64> expected;std::ifstream raw(file,std::ios::binary);raw.read(expected.data(),expected.size());if(!raw)throw std::runtime_error("Missing original module identity");routed=!std::memcmp(s->wram_h+0xb0000,expected.data(),expected.size());
  }
 }
 const auto executeBegin=std::chrono::steady_clock::now();
#if defined(__linux__)
 if(std::getenv("ALPHA_PROFILE_MAP_ONLY")){
  const auto *s=static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r));
  const bool enabled=s->wram_h[0x5da79]==2&&s->wram_h[0x5da7d]==1&&s->wram_h[0x5da81]==1;
  static bool previous=false;if(enabled!=previous){moncontrol(enabled);previous=enabled;}
 }
#endif
 int present=1;
 ok=ok&&alpha_saturn_pad(r,0,pad1)&&alpha_saturn_pad(r,1,pad2)&&
    (pacedAudio?alpha_saturn_step_paced(r,&present):alpha_saturn_step(r));
 const auto presentBegin=std::chrono::steady_clock::now();
#ifdef ALPHA_SATURN_D3D11
 if(present)ok=ok&&alpha_saturn_gpu_present(r);
#endif
 const auto audioBegin=std::chrono::steady_clock::now();
 unsigned audibleFrames=0;
 size_t n;while((n=alpha_saturn_audio(r,audio,2048))){
  audioFrames+=n;
  if(soundDump)soundDump.write(reinterpret_cast<const char*>(audio),n*4);
  crypto_hash_sha256_update(&sound,reinterpret_cast<const unsigned char*>(audio),n*4);
  for(size_t i=0;i<n;++i)audibleFrames+=audio[2*i]!=0||audio[2*i+1]!=0;
 }
 alpha_saturn_get_status(r,&status);musicTrace(static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r)));
 if(audioTimeline){
  const auto* machine=static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r));
  unsigned voices=0;for(unsigned slot=0;slot<32;++slot)voices+=machine->scsp_slot[slot].active!=0;
  audioTimeline<<status.fields<<','<<alpha_saturn_scene_key(r)<<','<<present<<','<<audioFrames<<','
               <<pad1<<','<<pad2<<','<<audibleFrames<<','<<voices<<'\n';
 }
 if(fieldTiming){const auto *s=static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r));auto ns=[](auto a,auto b){return std::chrono::duration_cast<std::chrono::nanoseconds>(b-a).count();};fieldTiming<<status.fields<<','<<unsigned(s->wram_h[0x5da79])<<','<<unsigned(s->wram_h[0x5da7d])<<','<<unsigned(s->wram_h[0x5da81])<<','<<ns(executeBegin,presentBegin)<<','<<ns(presentBegin,audioBegin)<<','<<ns(audioBegin,std::chrono::steady_clock::now())<<'\n';}
 if(std::getenv("ALPHA_DEV_ARCADE_PROGRESS")){
  const auto *s=static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r));static unsigned previous=~0u;unsigned opponent=s->wram_h[0x5dfec+0x11c];
  if(opponent!=previous){std::fprintf(stderr,"DEV_ARCADE_OPPONENT field=%llu p1=%u p2=%u health_assists=true\n",(unsigned long long)status.fields,unsigned(s->wram_h[0x5dbe4+0x11c]),opponent);previous=opponent;}
  if(opponent==2&&s->wram_h[0x5dbe4+0x11c]==17&&!targetStart){targetStart=status.fields;std::fprintf(stderr,"DEV_ARCADE_GEN_AKUMA_ENTRY first_field=%llu\n",(unsigned long long)targetStart);}
 }
 if(std::getenv("ALPHA_PLAYER_DATA_TRACE")){
  const auto *s=static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r));std::array<unsigned,8> values{};unsigned k=0;
  for(unsigned base:{0x5dbe4u,0x5dfecu})for(unsigned offset:{0x60u,0x62u,0x13au,0x170u})values[k++]=(unsigned(s->wram_h[base+offset])<<8)|s->wram_h[base+offset+1];
  static std::array<unsigned,8> previous{};
  if(values!=previous){std::fprintf(stderr,"PLAYER_LIFE_PROBE field=%llu phase=%u/%u/%u ids=%u,%u values=",(unsigned long long)status.fields,unsigned(s->wram_h[0x5da79]),unsigned(s->wram_h[0x5da7d]),unsigned(s->wram_h[0x5da81]),unsigned(s->wram_h[0x5dbe4+0x11c]),unsigned(s->wram_h[0x5dfec+0x11c]));for(unsigned v:values)std::fprintf(stderr,"%u,",v);std::fputc('\n',stderr);previous=values;}
 }
 if(auto *dest=std::getenv("ALPHA_BACKGROUND_TRAVEL_TRACE"))if(status.fields%8u==0u&&status.fields>=2500u){
  const auto *s=static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r));
  auto r16=[&](unsigned a){unsigned off=a-0x06000000u;return int16_t((unsigned(s->wram_h[off])<<8)|s->wram_h[off+1]);};
  auto r32=[&](unsigned a){unsigned off=a-0x06000000u;return (unsigned(s->wram_h[off])<<24)|(unsigned(s->wram_h[off+1])<<16)|(unsigned(s->wram_h[off+2])<<8)|s->wram_h[off+3];};
  static std::ofstream out(dest);out<<status.fields<<','<<unsigned(s->wram_h[0x5da79])<<','<<unsigned(s->wram_h[0x5da7d]);
  for(unsigned n=0;n<4;++n){unsigned p=r32(0x0605184cu+n*4u)&0x07ffffffu;out<<','<<p;
   if(p>=0x06000000u&&p<=0x060fff80u)for(unsigned off:{0x10u,0x20u,0x44u,0x46u})out<<','<<r16(p+off);else out<<",0,0,0,0";
  }
  for(unsigned reg:{0x70u,0x80u,0x90u,0x94u})out<<','<<int16_t(s->vdp2_reg[reg/2]);out<<'\n';
 }
 if(std::getenv("ALPHA_CHARACTER_TRACE")&&selectedCapture(status.fields)){const auto *s=static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r));std::fprintf(stderr,"CHARACTER_SELECTION field=%llu p1=%u p2=%u phase=%u/%u/%u\n",(unsigned long long)status.fields,unsigned(s->wram_h[0x5dbe4+0x11c]),unsigned(s->wram_h[0x5dfec+0x11c]),unsigned(s->wram_h[0x5da79]),unsigned(s->wram_h[0x5da7d]),unsigned(s->wram_h[0x5da81]));}
#ifndef ALPHA_SATURN_D3D11
 if(selectedCapture(status.fields))if(auto*dir=std::getenv("ALPHA_REFERENCE_IMAGES")){
  // Development reference only; this branch is excluded from the GPU player.
  std::vector<uint32_t> pixels(512*224);int w=0,h=0;if(!alpha_saturn_frame(r,pixels.data(),pixels.size(),&w,&h))return 1;
  std::filesystem::create_directories(dir);std::ofstream out(std::filesystem::path(dir)/("field-"+std::to_string(status.fields)+".reference.ppm"),std::ios::binary);out<<"P6\n"<<w<<' '<<h<<"\n255\n";for(int i=0;i<w*h;++i){char rgb[]{char(pixels[i]>>16),char(pixels[i]>>8),char(pixels[i])};out.write(rgb,3);}if(!out)return 1;
 }
#endif
 if(selectedCapture(status.fields))if(auto *dir=std::getenv("ALPHA_RENDER_DUMP")){
  if(std::getenv("ALPHA_PLAYER_STRUCT_CAPTURE")){const auto *s=static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r));std::filesystem::create_directories(dir);std::ofstream data(std::filesystem::path(dir)/("field-"+std::to_string(status.fields)+".players"),std::ios::binary);data.write(reinterpret_cast<const char*>(s->wram_h+0x5dbe4),0x810);}
  std::filesystem::create_directories(dir);const auto *s=static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r));
  // Graphics-only inspection input. Never loaded as an execution save state.
  auto copy=std::make_unique<saturn>(*s);copy->master.sys=copy->slave.sys=nullptr;copy->master.fault=copy->slave.fault=nullptr;copy->master.if_page=copy->slave.if_page=nullptr;copy->sound_cpu.sys=nullptr;copy->cur=nullptr;copy->cd.disc=nullptr;copy->cd.iso=nullptr;copy->cd.xfer=nullptr;copy->cd.part=nullptr;copy->cd.part_fad=nullptr;copy->vdp1_fb_override=copy->vdp1_mesh_override=nullptr;
  std::ofstream out(std::filesystem::path(dir)/("field-"+std::to_string(status.fields)+".render"),std::ios::binary);out.write(reinterpret_cast<const char*>(copy.get()),sizeof(*copy));if(!out)throw std::runtime_error("Cannot retain graphics-only fixture");
 }
 if(std::getenv("ALPHA_SCENE_STATES")){
  const auto *s=static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r));
  char memory[2*(0x140+0x40)+1];unsigned char bytes[0x140+0x40];std::copy_n(s->wram_h+0x5da70,0x140,bytes);std::copy_n(s->wram_h+0x7b2d0,0x40,bytes+0x140);sodium_bin2hex(memory,sizeof(memory),bytes,sizeof(bytes));
  if(status.fields==162||status.fields==240||status.fields==300||status.fields==400||status.fields==557||status.fields==600||status.fields==900||status.fields==1800||status.fields>=2060&&status.fields<=2072||status.fields>=2185&&status.fields<=2190)std::fprintf(stderr,"SCENE_MEMORY field=%llu bytes=%s\n",(unsigned long long)status.fields,memory);
 }
 if(trace){const auto *s=static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r));trace<<std::dec<<status.fields<<' '<<status.machine_cycles<<' '<<s->vdp1_commands<<' '<<s->vdp1_pixels<<' '<<std::hex<<status.master_pc<<' '<<status.slave_pc<<' '<<status.sound_pc<<' '<<bus_r32(const_cast<saturn*>(s),0x0607997c)<<' '<<bus_r32(const_cast<saturn*>(s),0x06079980);for(auto v:s->master.r)trace<<' '<<v;
 unsigned char playerDigest[32];char playerHex[65];crypto_hash_sha256(playerDigest,s->wram_h+0x5dbe4,0x810);sodium_bin2hex(playerHex,sizeof(playerHex),playerDigest,32);trace<<' '<<playerHex<<'\n';}
 }
 char state[65],stereo[65];unsigned char hash[32];state_hash(static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r)),state);crypto_hash_sha256_final(&sound,hash);sodium_bin2hex(stereo,sizeof(stereo),hash,32);double elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count();
 if(auto *path=std::getenv("ALPHA_PORT_TRACE")){
  auto *s=const_cast<saturn*>(static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r)));alpha_saturn_viewport_status view{};alpha_saturn_viewport_status_get(s,&view);
  std::ofstream out(path);out<<"{\"canvas_width\":"<<view.width<<",\"viewport_fault\":"<<view.fault<<",\"game_mode\":"<<bus_r32(s,0x0607997c)<<",\"player_adjusted\":["<<view.player_adjusted[0]<<','<<view.player_adjusted[1]<<"],\"meter_components\":["<<view.meter_components[0]<<','<<view.meter_components[1]<<"],\"meter_restored\":"<<view.meter_restored;
#ifdef ALPHA_SATURN_MEDNAFEN
  alpha_mednafen_stats cpu{};alpha_mednafen_stats_get(s,&cpu);out<<",\"mednafen_steps\":["<<cpu.instructions[0]<<','<<cpu.instructions[1]<<"],\"host_calls\":["<<cpu.host_calls[0]<<','<<cpu.host_calls[1]<<']';
#endif
  out<<"}\n";
 }
 if(std::getenv("ALPHA_CAMERA_STATS")){uint64_t adjusted[2]{};alpha_saturn_viewport_camera_stats(static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r)),adjusted);std::fprintf(stderr,"CAMERA_BOUNDS_ADJUSTED max=%llu min=%llu\n",(unsigned long long)adjusted[0],(unsigned long long)adjusted[1]);}
 if(!ok){
  std::fprintf(stderr,"%s\n",alpha_saturn_error(r));
  // Developer-only evidence of the exact resident module at a coverage stop.
  // This never resumes state or invents an original instruction-fetch trace.
  if(auto *path=std::getenv("ALPHA_FAULT_WRAM_HIGH")){
   const auto *s=static_cast<const saturn*>(alpha_saturn_diagnostic_machine(r));
   std::ofstream dump(path,std::ios::binary);dump.write(reinterpret_cast<const char*>(s->wram_h),sizeof(s->wram_h));
   if(!dump)std::fprintf(stderr,"Cannot retain native coverage-stop memory\n");
  }
 }
 if(auto *path=std::getenv("ALPHA_LAYOUT_REPORT")){
  std::ofstream out(path);out<<"{\"intro_presentations\":"<<stream.introFrames<<",\"super_parts\":["<<stream.superParts[0]<<','<<stream.superParts[1]<<"],\"super_min_x\":["<<stream.superMin[0]<<','<<stream.superMin[1]<<"],\"super_max_x\":["<<stream.superMax[0]<<','<<stream.superMax[1]<<"],\"scene_transitions\":[";
  for(unsigned n=0;n<stream.scenes.size();++n){if(n)out<<',';out<<"{\"field\":"<<stream.scenes[n].first<<",\"raster_intro\":"<<(stream.scenes[n].second?"true":"false")<<'}';}out<<"],\"scene_layout_presentations\":[";for(unsigned n=0;n<stream.layoutCounts.size();++n){if(n)out<<',';out<<stream.layoutCounts[n];}out<<"]}\n";
 }
 std::printf("{\"passed\":%s,\"fields\":%llu,\"cycles\":%llu,\"presentations\":%u,\"submissions\":%u,\"source_commands\":%llu,\"max_commands_per_submission\":%llu,\"material_upload_bytes\":%llu,\"guest_readback_requests\":%u,\"audio_frames\":%llu,\"audio_sha256\":\"%s\",\"state_sha256\":\"%s\",\"command_side_seconds\":%.6f,\"gpu_execution_tested\":false,\"scope\":\"Capture and native CPU flow only; any actual framebuffer read requires Windows GPU and fails this headless probe\"}\n",ok?"true":"false",(unsigned long long)status.fields,(unsigned long long)status.machine_cycles,stream.presentations,stream.submissions,(unsigned long long)stream.ops,(unsigned long long)stream.maxOps,(unsigned long long)stream.material,stream.readbacks,(unsigned long long)audioFrames,stereo,state,elapsed);alpha_saturn_destroy(r);return ok?0:1;
}
