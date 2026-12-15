#include "session.h"
#include "../gpu/preparation_lane.h"
#include "timing.h"
#include "dream/runtime/system.h"
#include "dream/runtime/pvr/core.h"
#include "dream/runtime/sh4/dmac.h"
#include "dream/runtime/holly/sysblock.h"
#include "dream/runtime/holly/g2dma.h"
#include "dream/runtime/aica/aica.h"
#include "dream/runtime/maple/maple.h"
#include "dream/runtime/sh4/ops.h"
#include "dream/runtime/sh4/native_control.h"
#include "dream/render/background.h"
#include "scif_port.h"
#include "dma_masks.h"
#include "pvr_dma.h"
#include "cart_ports.h"
#include "rtc.h"
#include "nvram.h"
#include "factory_eeprom.h"
#include "sound_drivers.h"
#include "native_memory.h"
#include "framebuffer_feedback.h"
#include "vmu_files.h"
#include <sodium.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <stdexcept>

namespace alpha::naomi {
namespace {
struct Stopped {};
struct Hooks final: dream::sh4::Hooks {
    dream::System& sys;const HostCallbacks& host;
    Hooks(dream::System& s,const HostCallbacks& h):sys(s),host(h){}
    void on_poll(dream::sh4::Ctx& c,dream::Memory& m)override{if(host.stopping())throw Stopped{};sys.on_poll(c,m);if(dream::sh4::native_control::state.pending)return;c.next_event=std::min(c.next_event,c.cycles+2048);}
    void on_trapa(dream::sh4::Ctx& c,dream::Memory& m,std::uint32_t imm)override{sys.on_trapa(c,m,imm);}
    void on_rte(dream::sh4::Ctx& c,dream::Memory& m)override{sys.on_rte(c,m);}
    bool in_exception_frame()const noexcept override{return sys.in_exception_frame();}
    void on_untranslated(dream::sh4::Ctx& c,dream::Memory& m,std::uint32_t target)override{
        const auto physical=target&0x1fffffffu;
        if(physical>=0x0c000000u&&physical+128<=0x0e000000u){std::fprintf(stderr,"NAOMI_TRACE_TARGET from=%08x target=%08x bytes=",c.pc,target);for(unsigned i=0;i<128;++i)std::fprintf(stderr,"%02x",m.read8(target+i));std::fputc('\n',stderr);}
        char error[160];std::snprintf(error,sizeof(error),"Uncompiled NAOMI target %08X from %08X",target,c.pc);throw std::runtime_error(error);
    }
};

void load_sections(dream::mem::DcMemory& m,std::span<const std::uint8_t> game){
    auto word=[&](unsigned at){std::uint32_t v;std::memcpy(&v,game.data()+at,4);return v;};
    for(unsigned i=0;i<8;++i){unsigned pos=0x360+i*12,offset=word(pos),address=word(pos+4)&0x1fffffffu,size=word(pos+8);
        if(offset==0xffffffffu)return;
        if(!size||std::uint64_t(offset)+size>game.size()||address<0x0c000000u||std::uint64_t(address)+size>0x0e000000u)
            throw std::runtime_error("Invalid NAOMI game section");
        std::memcpy(m.ram()+(address&0x1ffffffu),game.data()+offset,size);
    }
    throw std::runtime_error("Missing NAOMI section terminator");
}
void copy_feedback(dream::mem::DcMemory& m,const dream::render::FramebufferInfo& f,std::span<const std::uint32_t> encoded){
    copy_encoded_feedback({m.vram(),m.vram_size()},f,encoded);
}
}
std::vector<std::uint8_t> load_game(const std::filesystem::path& path){
    std::ifstream f(path,std::ios::binary|std::ios::ate);if(!f||f.tellg()!=180355072)throw std::runtime_error("Select the supported NAOMI Zero 3 Upper game file");
    std::vector<std::uint8_t> data(std::size_t(f.tellg()));f.seekg(0);f.read(reinterpret_cast<char*>(data.data()),data.size());if(!f)throw std::runtime_error("Cannot read NAOMI game file");
    std::array<unsigned char,32> hash{},expected{};crypto_hash_sha256(hash.data(),data.data(),data.size());
    sodium_hex2bin(expected.data(),expected.size(),"270668c7d28ab3cc0bbf04aa4b13a58313b8bda9f1bff960f65dd806877bd9a2",64,nullptr,nullptr,nullptr);
    if(hash!=expected||std::memcmp(data.data(),"NAOMI           ",16))throw std::runtime_error("NAOMI game file does not match this native build");
    return data;
}
void run_game(std::span<const std::uint8_t> image,const std::filesystem::path& save,const HostCallbacks& host){
    if(image.size()!=180355072||!host.render||!host.input||!host.vblank||!host.audio||!host.stopping)throw std::runtime_error("Incomplete NAOMI host contract");
    alpha::gpu::coreRole(1,"NAOMI ordered game and sound");
    alpha::gpu::PreparationLane<std::pair<std::vector<DrawCommand>,std::vector<std::uint32_t>>> geometry(2,"NAOMI geometry preparation");
    alpha::gpu::EncodedResourcePlanner resourcePlanner;
    alpha::gpu::PreparationLane<alpha::gpu::PreparedEncodedUpload> resources(3,"NAOMI encoded resource preparation");
    dream::System sys(dream::mem::DcMemory::Hardware::Naomi);auto& m=sys.memory;auto& c=sys.ctx;m.prohibit_bios_access=true;sys.install();Hooks hooks(sys,host);dream::sh4::set_hooks(&hooks);
    memory::Scope nativeRam(m);
    LanguageScope language(host.language);
    dream::sh4::native_control::Scope nativeControl(host.native_dispatch);
    std::fprintf(stderr,"NAOMI_NATIVE_DISPATCH enabled=%d requested=%d\n",int(dream::sh4::native_control::state.enabled),int(host.native_dispatch));
    sys.spg.set_frame_rate(rateNumerator,rateDenominator);
    dream::pvr::Core pvr(sys.sched,sys.holly,sys.spg,m);m.map_mmio(pvr.kRegBase,pvr.kRegEnd,&pvr);m.map_mmio(pvr.kFifoBase,pvr.kFifoEnd,&pvr);
    dream::sh4::Dmac dmac(m);dream::holly::SysBlock sb(dmac,sys.holly,m,pvr);m.map_p4(dmac.kBase,dmac.kEnd,&dmac);m.map_mmio(sb.kBase,sb.kEnd,&sb);
    ScifPort scif;m.map_p4(scif.kBase,scif.kEnd,&scif);DisabledDmaMasks masks;m.map_mmio(masks.kBase,masks.kEnd,&masks);
    dream::holly::G2Dma g2(sys.sched,sys.holly,m);m.map_mmio(g2.kBase,g2.kEnd,&g2);PvrDma dma(m,dmac,sys.holly);m.map_mmio(dma.kBase,dma.kEnd,&dma);
    G1Dma g1(sys.sched,sys.holly,m);g1.set_rom_image(image);m.map_mmio(g1.kBase,g1.kEnd,&g1);CartridgePorts cart(g1);m.map_mmio(cart.kBase,cart.kEnd,&cart);
    dream::aica::Aica aica(sys.sched,sys.holly,m);m.map_mmio(aica.kRegBase,aica.kRegEnd,&aica);aica.on_arm_release=[&]{aica.arm.set_native_executor(select_sound_driver({m.aram(),m.aram_size()}));};
    Rtc rtc(sys.sched);m.map_mmio(rtc.kBase,rtc.kEnd,&rtc);dream::mem::NullRegion cache;m.map_p4(0xf0000000u,0xf6000000u,&cache);
    dream::maple::Bus maple(sys.sched,sys.holly,m);auto device=std::make_unique<Jvs>();auto* jvs=device.get();jvs->vmu_enabled=bool(host.vmu_cards);load_eeprom(save,make_factory_eeprom(host.language),*jvs);maple.attach(0,std::move(device));m.map_mmio(maple.kBase,maple.kEnd,&maple);
    std::array<std::filesystem::path,2> mounted{};std::array<vmu::Card*,2> cards{};
    if(host.vmu_cards)for(unsigned p=1;p<=2;++p)maple.attach(p,std::make_unique<dream::maple::Controller>());
    auto updateCards=[&]{if(!host.vmu_cards)return;auto wanted=host.vmu_cards();for(unsigned p=0;p<2;++p)if(wanted[p]!=mounted[p]){
        if(cards[p])std::fprintf(stderr,"NAOMI_VMU player=%u reads=%llu writes=%llu ejected=true\n",p+1,(unsigned long long)cards[p]->reads,(unsigned long long)cards[p]->writes);
        std::unique_ptr<vmu::Card> card;if(!wanted[p].empty())card=std::make_unique<vmu::Card>(wanted[p]);cards[p]=card.get();maple.attach_expansion(p+1,0,std::move(card));mounted[p]=wanted[p];std::fprintf(stderr,"NAOMI_VMU player=%u port=%u slot=0 inserted=%d\n",p+1,p+1,int(cards[p]!=nullptr));
    }};updateCards();
    std::vector<std::int16_t> audio;audio.reserve(4096);aica.on_sample=[&](auto left,auto right){audio.push_back(left);audio.push_back(right);if(audio.size()>=2048){host.audio(audio);audio.clear();}};
    sys.spg.on_vblank_out=[&]{if(host.stopping())throw Stopped{};if(!audio.empty()){host.audio(audio);audio.clear();}if(host.inspect)host.inspect(sys.spg.frames(),{m.ram(),m.ram_size()});host.vblank(sys.spg.frames());updateCards();for(unsigned p=0;p<2;++p)jvs->inputs[p]=host.input(p);maple.vblank();};
    pvr.on_render=[&](const auto& stream){
        DrawPacket packet;if(!dream::render::describe_write_framebuffer(pvr.reg_block(),640,480,packet.destination))throw std::runtime_error("Unsupported NAOMI render target");
        packet.width=packet.destination.width;packet.height=packet.destination.height;std::copy_n(pvr.reg_block(),2048,packet.registers.begin());
        const auto width=packet.width,height=packet.height;const auto* video=m.vram();const auto videoBytes=m.vram_size();
        auto prepared=geometry.start([&stream,&packet,video,videoBytes,width,height]{auto start=std::chrono::steady_clock::now();dream::render::DisplayList list;list.feed_stream(stream.data(),stream.size());dream::render::add_background(list.frame(),packet.registers.data(),video,videoBytes);auto commands=prepare_geometry(list.frame(),width,height);auto tiles=prepare_tiles(commands,width,height);packet.geometry_prepare_ns=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count();return std::pair{std::move(commands),std::move(tiles)};});
        auto planned=resources.start([&resourcePlanner,&packet,video,videoBytes]{auto start=std::chrono::steady_clock::now();auto result=resourcePlanner.prepare({video,videoBytes});packet.resource_prepare_ns=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count();return result;});
        // Join both readers even if either preparation fails: neither may
        // outlive the packet / game memory captured by these jobs.
        std::pair<std::vector<DrawCommand>,std::vector<std::uint32_t>> geometryResult;
        std::exception_ptr preparationError;
        try{geometryResult=prepared.get();}catch(...){preparationError=std::current_exception();}
        try{packet.prepared_video=planned.get();}catch(...){if(!preparationError)preparationError=std::current_exception();}
        if(preparationError)std::rethrow_exception(preparationError);
        packet.commands=std::move(geometryResult.first);packet.tiles=std::move(geometryResult.second);
        // VRAM remains immutable through the synchronous callback, including
        // window-thread uploads. Only then may feedback modify it / game resume.
        const auto target=packet.destination;auto encoded=host.render(std::move(packet));copy_feedback(m,target,encoded);
    };
    m.on_unmapped=[&](auto address,auto size,bool write){char error[160];std::snprintf(error,sizeof(error),"Unmapped NAOMI access %08X width=%u write=%u PC=%08X",address,size,unsigned(write),c.pc);throw std::runtime_error(error);};
    load_sections(m,image);dream::sh4::write_sr(c,0x60000000);dream::sh4::write_fpscr(c,0x40001);c.r[15]=0x0c00f400;c.pr=0xffffffff;
    std::fprintf(stderr,"NAOMI_NATIVE bios_file=false bios_memory_access=prohibited sound=cold-game-only cpu=static-native decoder_fallback=false roles=4\n");
    try{dream::sh4::run_guest(c,m,0x8c021000);}catch(const Stopped&){}
    if(!audio.empty())host.audio(audio);
    for(unsigned p=0;p<2;++p)if(cards[p])std::fprintf(stderr,"NAOMI_VMU_END player=%u reads=%llu writes=%llu\n",p+1,(unsigned long long)cards[p]->reads,(unsigned long long)cards[p]->writes);
    std::fprintf(stderr,"NAOMI_NATIVE_END frames=%llu renders=%llu arm_compiled=%llu arm_interpreted=%llu faults=%llu\n",(unsigned long long)sys.spg.frames(),(unsigned long long)pvr.renders,(unsigned long long)aica.arm.compiled_instructions,(unsigned long long)aica.arm.interpreted_instructions,(unsigned long long)m.faults().total());
    dream::sh4::set_hooks(nullptr);
}
}
