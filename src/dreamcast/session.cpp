#include "session.h"
#include "boot_logo.h"
#include "character_modules.h"
#include "ending_modules.h"
#include "language_resources.h"
#include "menu_layout.h"
#include "../gpu/preparation_lane.h"
#include "../naomi/timing.h"
#include "../naomi/native_memory.h"
#include "../naomi/vmu_files.h"
#include "../naomi/framebuffer_feedback.h"
#include "../naomi/pvr_dma.h"
#include "../naomi/scif_port.h"
#include "../naomi/rtc.h"
#include "../naomi/dma_masks.h"
#include "dream/runtime/system.h"
#include "dream/runtime/pvr/core.h"
#include "dream/runtime/sh4/dmac.h"
#include "dream/runtime/holly/sysblock.h"
#include "dream/runtime/holly/g2dma.h"
#include "dream/runtime/aica/aica.h"
#include "dream/runtime/hle/bios.h"
#include "dream/runtime/gdrom/disc.h"
#include "dream/runtime/sh4/native_control.h"
#include "dream/render/background.h"
#include "sound_drivers.h"
#include <sodium.h>
#include <fstream>
#include <ctime>
#include <cstring>
#include <cstdio>
#include <algorithm>
#include <array>
#include <stdexcept>
namespace alpha::dreamcast {
using namespace alpha::naomi;
namespace {
struct Stopped{};
// Matching Service probes for legacy modem/external hardware once at startup.
// This PC service profile has neither device. Permit only the five observed
// read probes; a different address, width or write remains a hard error.
struct AbsentLegacyDevice final:dream::mem::MmioHandler {
 std::uint32_t read(std::uint32_t a,unsigned width)override {
  if((width==1&&(a==0x00600000||a==0x00600004))||(width==4&&(a==0x01000400||a==0x01000800||a==0x01001400)))return 0;
  throw std::runtime_error("Unexpected Dreamcast legacy-device probe");
 }
 void write(std::uint32_t,std::uint32_t,unsigned)override{throw std::runtime_error("Unexpected Dreamcast legacy-device write");}
};
struct Hooks final:dream::sh4::Hooks {
 dream::System& sys;const HostCallbacks& host;Hooks(dream::System&s,const HostCallbacks&h):sys(s),host(h){}
 void on_poll(dream::sh4::Ctx& c,dream::Memory&m)override{if(host.stopping())throw Stopped{};sys.on_poll(c,m);if(dream::sh4::native_control::state.pending)return;c.next_event=std::min(c.next_event,c.cycles+2048);}
 void on_trapa(dream::sh4::Ctx&c,dream::Memory&m,std::uint32_t i)override{sys.on_trapa(c,m,i);}
 void on_rte(dream::sh4::Ctx&c,dream::Memory&m)override{sys.on_rte(c,m);}
 bool in_exception_frame()const noexcept override{return sys.in_exception_frame();}
 void on_untranslated(dream::sh4::Ctx&c,dream::Memory&m,std::uint32_t target)override{if(activate_ending_module(target,sys.memory,host.language)||activate_character_module(target,sys.memory)){dream::sh4::call_indirect(c,m,target);return;}std::fprintf(stderr,"DC_TRACE_TARGET from=%08x target=%08x bytes=",c.pc,target);for(unsigned i=0;i<128;++i)std::fprintf(stderr,"%02x",m.read8(target+i));std::fputc('\n',stderr);char error[128];std::snprintf(error,sizeof(error),"Uncompiled Dreamcast target %08X from %08X",target,c.pc);throw std::runtime_error(error);}
};
void require_boot(std::span<const std::uint8_t>b){unsigned char digest[32],expected[32];crypto_hash_sha256(digest,b.data(),b.size());sodium_hex2bin(expected,32,"497b38ee883280be3dfc788fd2d4355ed583c1e9af84486a196bdf2b6dc4cca9",64,nullptr,nullptr,nullptr);if(std::memcmp(digest,expected,32))throw std::runtime_error("Dreamcast game executable does not match Matching Service v1.002");}
}
Game load_game(const std::filesystem::path&p,const std::function<void(unsigned)>&progress){
 if(progress)progress(5);std::string error;auto disc=dream::gdrom::open_disc(p,error);if(!disc)throw std::runtime_error(error);auto hd=disc->hd_track();if(!hd)throw std::runtime_error("Dreamcast high-density game track is missing");
 std::array<std::uint8_t,2048> sector{};if(!disc->read_user(hd->lba,sector.data())||std::memcmp(sector.data(),"SEGA SEGAKATANA ",15)||std::memcmp(sector.data()+0x40,"T1230M",6))throw std::runtime_error("Select Dreamcast Zero 3 for Matching Service (Japan), T1230M");
 Game game;game.disc=std::filesystem::absolute(p);game.boot.resize(1778144);for(std::size_t at=0;at<game.boot.size();at+=2048){if(!disc->read_user(548131+at/2048,sector.data()))throw std::runtime_error("Cannot read Dreamcast game executable");std::memcpy(game.boot.data()+at,sector.data(),std::min<std::size_t>(2048,game.boot.size()-at));if(progress)progress(10+80*at/game.boot.size());}require_boot(game.boot);if(progress)progress(100);return game;
}
void run_game(const Game&image,const std::filesystem::path&save,const HostCallbacks&host){
 if(image.boot.size()!=1778144||!host.render||!host.input||!host.vblank||!host.audio||!host.stopping)throw std::runtime_error("Incomplete Dreamcast host contract");require_boot(image.boot);
 alpha::gpu::coreRole(1,"Dreamcast ordered game and sound");alpha::gpu::PreparationLane<std::pair<std::vector<DrawCommand>,std::vector<std::uint32_t>>>geometry(2,"Dreamcast geometry preparation");alpha::gpu::PreparationLane<std::vector<std::uint32_t>>resources(3,"Dreamcast resource preparation");
 dream::System sys;auto&m=sys.memory;auto&c=sys.ctx;memory::Scope ram(m);LocalizationScope localization(host.language,m);dream::sh4::native_control::Scope control(host.native_dispatch);
 reset_character_modules();reset_ending_modules();std::string error;auto disc=dream::gdrom::open_disc(image.disc,error);if(!disc)throw std::runtime_error(error);dream::hle::Bios services(sys);services.attach_disc(disc.get());services.set_native_storage(true);services.on_read_complete=[&](auto lba,auto sectors,auto destination){install_character_module(lba,sectors,destination,m);install_ending_module(lba,sectors,destination,m);localize_resource_read(lba,sectors,destination,m);};services.set_locale(dream::hle::Language::Japanese,dream::hle::Region::Japan,dream::hle::Broadcast::Ntsc);
 if(std::filesystem::exists(save)){auto flash=vmu::read(save);if(flash.size()!=dream::hle::Flash::kSize)throw std::runtime_error("Invalid Dreamcast platform save");std::memcpy(m.flash(),flash.data(),flash.size());}
 sys.install();services.setup_boot(0x8c010000);m.prohibit_bios_access=true;Hooks hooks(sys,host);dream::sh4::set_hooks(&hooks);struct Reset{~Reset(){dream::sh4::set_hooks(nullptr);}}reset;
 sys.spg.set_frame_rate(60,1);dream::pvr::Core pvr(sys.sched,sys.holly,sys.spg,m);m.map_mmio(pvr.kRegBase,pvr.kRegEnd,&pvr);m.map_mmio(pvr.kFifoBase,pvr.kFifoEnd,&pvr);dream::sh4::Dmac dmac(m);m.map_p4(dmac.kBase,dmac.kEnd,&dmac);dream::holly::SysBlock sb(dmac,sys.holly,m,pvr);m.map_mmio(sb.kBase,sb.kEnd,&sb);dream::holly::G2Dma g2(sys.sched,sys.holly,m);m.map_mmio(g2.kBase,g2.kEnd,&g2);PvrDma dma(m,dmac,sys.holly);m.map_mmio(dma.kBase,dma.kEnd,&dma);
 dream::aica::Aica aica(sys.sched,sys.holly,m);m.map_mmio(aica.kRegBase,aica.kRegEnd,&aica);aica.on_arm_release=[&]{aica.arm.set_native_executor(select_sound_driver({m.aram(),m.aram_size()}));};Rtc rtc(sys.sched);auto rtcState=rtc.save_state();rtcState.counter=std::uint32_t(std::time(nullptr))+631152000u;rtc.restore_state(rtcState);m.map_mmio(rtc.kBase,rtc.kEnd,&rtc);
 dream::mem::RegisterFile bsc(0xff800000,0x50/4),ubc(0xff200000,0x24/4),cpg(0xffc00000,4),onchipRtc(0xffc80000,0x40/4);m.map_p4(0xff800000,0xff800050,&bsc);m.map_p4(0xff200000,0xff200024,&ubc);m.map_p4(0xffc00000,0xffc00010,&cpg);m.map_p4(0xffc80000,0xffc80040,&onchipRtc);dream::mem::NullRegion cache;m.map_p4(0xf0000000,0xf6000000,&cache);ScifPort scif;m.map_p4(scif.kBase,scif.kEnd,&scif);
 AbsentLegacyDevice absent;m.map_mmio(0x00600000,0x00600008,&absent);m.map_mmio(0x01000400,0x01000404,&absent);m.map_mmio(0x01000800,0x01000804,&absent);m.map_mmio(0x01001400,0x01001404,&absent);
 DisabledDmaMasks dmaMasks;m.map_mmio(dmaMasks.kBase,dmaMasks.kEnd,&dmaMasks);dream::mem::RegisterFile driveTiming(0x005f7400,0x100/4);m.map_mmio(0x005f7400,0x005f7500,&driveTiming);
 dream::maple::Bus maple(sys.sched,sys.holly,m);m.map_mmio(maple.kBase,maple.kEnd,&maple);std::array<dream::maple::Controller*,2>pads{};std::array<vmu::Card*,2>cards{};std::array<std::filesystem::path,2>mounted{};
 for(unsigned p=0;p<2;++p){auto pad=std::make_unique<dream::maple::Controller>();pads[p]=pad.get();maple.attach(p,std::move(pad));}
 auto updateCards=[&]{if(!host.vmu_cards)return;auto wanted=host.vmu_cards();for(unsigned p=0;p<2;++p)if(wanted[p]!=mounted[p]){std::unique_ptr<vmu::Card>card;if(!wanted[p].empty())card=std::make_unique<vmu::Card>(wanted[p]);cards[p]=card.get();maple.attach_expansion(p,0,std::move(card));mounted[p]=wanted[p];std::fprintf(stderr,"DREAMCAST_VMU player=%u port=%u slot=0 inserted=%d\n",p+1,p,int(cards[p]!=nullptr));}};updateCards();
 std::vector<std::int16_t>audio;audio.reserve(4096);aica.on_sample=[&](auto left,auto right){audio.push_back(left);audio.push_back(right);if(audio.size()>=2048){host.audio(audio);audio.clear();}};
 sys.spg.on_vblank_out=[&]{if(host.stopping())throw Stopped{};if(!audio.empty()){host.audio(audio);audio.clear();}if(host.inspect)host.inspect(sys.spg.frames(),{m.ram(),m.ram_size()});host.vblank(sys.spg.frames());updateCards();for(unsigned p=0;p<2;++p){const auto bits=host.input(p);auto&pad=pads[p]->state;pad.buttons=0xffff;constexpr unsigned game[]={10,11,12,13,9,8,6,5,15},dc[]={7,6,5,4,10,9,2,1,3};for(unsigned i=0;i<9;++i)if(bits&(1u<<game[i]))pad.buttons&=~(1u<<dc[i]);pad.ltrigger=(bits&(1u<<7))?255:0;pad.rtrigger=(bits&(1u<<4))?255:0;}maple.vblank();};
 pvr.on_render=[&](const auto&stream){DrawPacket packet;if(!dream::render::describe_write_framebuffer(pvr.reg_block(),640,480,packet.destination))throw std::runtime_error("Unsupported Dreamcast render target");packet.width=packet.destination.width;packet.height=packet.destination.height;std::copy_n(pvr.reg_block(),2048,packet.registers.begin());const auto w=packet.width,h=packet.height;const auto*video=m.vram();const auto size=m.vram_size();auto prepared=geometry.start([&]{dream::render::DisplayList list;list.feed_stream(stream.data(),stream.size());dream::render::add_background(list.frame(),packet.registers.data(),video,size);auto commands=prepare_geometry(list.frame(),w,h);orderBootLogo(commands);auto tiles=prepare_tiles(commands,w,h);return std::pair{std::move(commands),std::move(tiles)};});auto copied=resources.start([&]{std::vector<std::uint32_t>out(size/4);std::memcpy(out.data(),video,size);return out;});auto[commands,tiles]=prepared.get();packet.commands=std::move(commands);packet.tiles=std::move(tiles);packet.video_memory=copied.get();auto target=packet.destination;auto encoded=host.render(std::move(packet));copy_encoded_feedback({m.vram(),m.vram_size()},target,encoded);};
 m.on_unmapped=[&](auto a,auto width,bool write){char message[144];std::snprintf(message,sizeof(message),"Unmapped Dreamcast access %08X width=%u write=%u PC=%08X",a,width,unsigned(write),c.pc);throw std::runtime_error(message);};
 std::memcpy(m.ram()+0x10000,image.boot.data(),image.boot.size());fix_world_tour_tile(m);std::fprintf(stderr,"DREAMCAST_NATIVE bios_file=false bios_memory_access=prohibited cpu=static-native sound=static-native gpu=host-required roles=4 language=%s ram=%u vram=%u aram=%u\n",languageArgument(host.language),m.ram_size(),m.vram_size(),m.aram_size());try{dream::sh4::run_guest(c,m,0x8c010000);}catch(const Stopped&){}if(!audio.empty())host.audio(audio);vmu::write(save,{m.flash(),dream::hle::Flash::kSize});for(unsigned p=0;p<2;++p)if(cards[p])std::fprintf(stderr,"DREAMCAST_VMU_END player=%u reads=%llu writes=%llu\n",p+1,(unsigned long long)cards[p]->reads,(unsigned long long)cards[p]->writes);std::fprintf(stderr,"DREAMCAST_NATIVE_END frames=%llu renders=%llu arm_compiled=%llu arm_interpreted=%llu faults=%llu\n",(unsigned long long)sys.spg.frames(),(unsigned long long)pvr.renders,(unsigned long long)aica.arm.compiled_instructions,(unsigned long long)aica.arm.interpreted_instructions,(unsigned long long)m.faults().total());
}
}
