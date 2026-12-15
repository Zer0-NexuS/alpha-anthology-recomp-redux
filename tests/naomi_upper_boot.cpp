// Development-only strict AOT bring-up. Optional native Vulkan renderer; no CPU fallback.
#include <cstdio>
#include <cstring>
#include <cstdlib>
#if defined(__linux__)
#include <execinfo.h>
#endif
#include <fstream>
#include <limits>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <sstream>
#include <vector>
#include <unordered_set>
#include "dream/runtime/mem/dc_memory.h"
#include "dream/runtime/sh4/abi.h"
#include "dream/runtime/sh4/ops.h"
#include "dream/runtime/system.h"
#include "dream/runtime/pvr/core.h"
#include "dream/runtime/sh4/dmac.h"
#include "dream/runtime/holly/sysblock.h"
#include "dream/runtime/holly/g2dma.h"
#include "dream/runtime/maple/maple.h"
#include "scif_port.h"
#include "dma_masks.h"
#include "pvr_dma.h"
#include "cart_ports.h"
#include "rtc.h"
#include "jvs.h"
#include "nvram.h"
#include "dream/runtime/aica/aica.h"
#include "naomi_aica_fixture.h"
#ifdef ALPHA_NAOMI_GRAPHICS
#include "frame_renderer.h"
#endif
#ifdef ALPHA_NAOMI_REFERENCE
#include "dream/runtime/devinterp/interpreter.h"
#else
#include "../cache/aot/naomi_sound/sound_drivers.h"
#endif

struct Hooks final : dream::sh4::Hooks {
    dream::System& sys;
    explicit Hooks(dream::System& s) : sys(s) {}
    std::uint64_t limit = 20000000;
#ifdef ALPHA_NAOMI_REFERENCE
    std::uint64_t exception_instructions=0;
    std::function<void(std::uint32_t,std::uint32_t)> observe_indirect;
#endif
    void on_poll(dream::sh4::Ctx& c, dream::Memory& m) override {
        if (c.cycles >= limit) throw std::runtime_error("cycle budget reached");
        sys.on_poll(c, m);
        c.next_event = std::min(c.next_event, c.cycles + 2048);
    }
    void on_trapa(dream::sh4::Ctx& c, dream::Memory& m, std::uint32_t imm) override {
        sys.on_trapa(c, m, imm);
    }
    void on_rte(dream::sh4::Ctx& c, dream::Memory& m) override {
        sys.on_rte(c, m);
    }
    void on_untranslated(dream::sh4::Ctx& c, dream::Memory& m, std::uint32_t target) override {
#ifdef ALPHA_NAOMI_REFERENCE
        // The separate decoder must also execute the game's actual copied IRQ
        // vector. Native builds compile this path out and require static code.
        if(sys.in_exception_frame()&&(target&0x1fffffff)>=0x0c00f400&&
           (target&0x1fffffff)<0x0c010000) {
            dream::devinterp::Options options;options.call_translated=false;
            options.max_instructions=limit;options.on_indirect=observe_indirect;
            dream::devinterp::Stats stats;
            try {
                const auto stop=dream::devinterp::run(c,m,0,options,&stats);
                if(stop!=dream::devinterp::Stop::Rte)throw std::runtime_error("copied IRQ did not return through RTE");
            } catch(...) {exception_instructions+=stats.instructions;throw;}
            exception_instructions+=stats.instructions;return;
        }
#endif
        std::fprintf(stderr, "UNTRANSLATED target=%08x from=%08x\n", target, c.pc);
        throw std::runtime_error("missing native target");
    }
    bool in_exception_frame() const noexcept override { return sys.in_exception_frame(); }
};

#ifdef ALPHA_NAOMI_REFERENCE
struct ArmObservation {
    const std::uint8_t* ram;
    std::map<std::uint32_t,std::uint32_t> bios,game;
    static void observe(void* opaque,std::uint32_t pc,std::uint32_t opcode) {
        auto& self=*static_cast<ArmObservation*>(opaque);
        std::uint32_t entry;std::memcpy(&entry,self.ram,sizeof entry);
        if(pc&3||pc>=0x40000)throw std::runtime_error("observed ARM code outside retained image");
        auto* rows=entry==0xea000142?&self.bios:entry==0xea00003e?&self.game:nullptr;
        if(!rows)throw std::runtime_error("unknown observed ARM program identity");
        auto [at,inserted]=rows->emplace(pc,opcode);
        if(!inserted&&at->second!=opcode)throw std::runtime_error("observed mutable ARM instruction");
    }
    void save(const char* prefix) const {
        if(!prefix)return;
        for(auto pair:{std::pair{"bios",&bios},std::pair{"game",&game}}) {
            std::ofstream f(std::string(prefix)+"-"+pair.first+".json");f<<"{\n";
            bool first=true;
            for(auto [pc,opcode]:*pair.second) {
                char row[80];std::snprintf(row,sizeof row,"%s\"0x%08x\":\"0x%08x\"",first?"":",\n",pc,opcode);
                f<<row;first=false;
            }
            f<<"\n}\n";f.flush();if(!f)throw std::runtime_error("ARM observation write failed");
        }
    }
};
#endif

void load(dream::mem::DcMemory& m, const std::string& name, unsigned address, unsigned size) {
    std::ifstream file(name, std::ios::binary | std::ios::ate);
    if (!file || file.tellg() != size) throw std::runtime_error("invalid section: " + name);
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(m.ram() + (address & (m.ram_size() - 1))), size))
        throw std::runtime_error("short section read");
}

int main(int argc, char** argv) {
    if (argc < 2 || argc > 3) return 2;
    const bool cold_aica=
#ifdef ALPHA_NAOMI_NATIVE_SERVICES
        true;
#else
        std::getenv("ALPHA_NAOMI_COLD_AICA")!=nullptr;
#endif
    dream::System sys(dream::mem::DcMemory::Hardware::Naomi);
    auto& m = sys.memory;
#ifdef ALPHA_NAOMI_NATIVE_SERVICES
    m.prohibit_bios_access=true;
#endif
    auto& c = sys.ctx;
    Hooks h(sys);
    std::uint64_t interpreted = 0;
    sys.install();
    dream::pvr::Core pvr(sys.sched, sys.holly, sys.spg, m);
    m.map_mmio(dream::pvr::Core::kRegBase, dream::pvr::Core::kRegEnd, &pvr);
    m.map_mmio(dream::pvr::Core::kFifoBase, dream::pvr::Core::kFifoEnd, &pvr);
    dream::sh4::Dmac dmac(m);
    dream::holly::SysBlock sb(dmac, sys.holly, m, pvr);
    m.map_p4(dream::sh4::Dmac::kBase, dream::sh4::Dmac::kEnd, &dmac);
    m.map_mmio(dream::holly::SysBlock::kBase, dream::holly::SysBlock::kEnd, &sb);
    alpha::naomi::ScifPort scifPort;
    m.map_p4(scifPort.kBase,scifPort.kEnd,&scifPort);
    alpha::naomi::DisabledDmaMasks dmaMasks;
    m.map_mmio(dmaMasks.kBase,dmaMasks.kEnd,&dmaMasks);
    dream::holly::G2Dma g2(sys.sched,sys.holly,m);
    m.map_mmio(g2.kBase,g2.kEnd,&g2);
    alpha::naomi::PvrDma pvrDma(m,dmac,sys.holly);
    m.map_mmio(pvrDma.kBase,pvrDma.kEnd,&pvrDma);
    alpha::naomi::G1Dma g1(sys.sched,sys.holly,m);
    m.map_mmio(g1.kBase,g1.kEnd,&g1);
    alpha::naomi::CartridgePorts cart(g1);
    m.map_mmio(cart.kBase,cart.kEnd,&cart);
    dream::aica::Aica aica(sys.sched,sys.holly,m);
#ifdef ALPHA_NAOMI_REFERENCE
    ArmObservation armObservation{m.aram()};
    const auto* armTrace=std::getenv("ALPHA_NAOMI_ARM_TRACE");
    if(armTrace)aica.arm.observe_instructions(&ArmObservation::observe,&armObservation);
#endif
    m.map_mmio(aica.kRegBase,aica.kRegEnd,&aica);
    alpha::naomi::Rtc rtc(sys.sched);
    m.map_mmio(rtc.kBase,rtc.kEnd,&rtc);
#ifndef ALPHA_NAOMI_REFERENCE
    aica.on_arm_release=[&] {
        if(cold_aica){std::uint32_t entry;std::memcpy(&entry,m.aram(),4);
            if(entry!=0xea00003eu)throw std::runtime_error("cold sound bootstrap attempted a BIOS driver");}
        aica.arm.set_native_executor(alpha::naomi::select_sound_driver({m.aram(),m.aram_size()}));
    };
#endif
    std::vector<std::uint8_t> cartridgeImage;
    dream::mem::NullRegion cache;
    m.map_p4(0xf0000000, 0xf6000000, &cache);
    dream::maple::Bus maple(sys.sched, sys.holly, m);
    auto board=std::make_unique<alpha::naomi::Jvs>();
    auto* jvs=board.get();
    maple.attach(0,std::move(board));
    m.map_mmio(dream::maple::Bus::kBase, dream::maple::Bus::kEnd, &maple);
    struct InputEvent {std::uint64_t frame;std::array<std::uint32_t,2> players;};
    std::vector<InputEvent> input_events;std::size_t input_cursor=0;
    sys.spg.on_vblank_out = [&] {
        while(input_cursor<input_events.size()&&input_events[input_cursor].frame<=sys.spg.frames()) {
            const auto& event=input_events[input_cursor++];jvs->inputs=event.players;
            std::fprintf(stderr,"NATIVE_INPUT frame=%llu p1=%08x p2=%08x\n",
                (unsigned long long)sys.spg.frames(),jvs->inputs[0],jvs->inputs[1]);
        }
        maple.vblank();
    };
    dream::sh4::write_sr(c, 0x60000000);
    dream::sh4::write_fpscr(c, 0x00040001);
    c.r[15] = 0x0c00f400;
    c.pr = 0xffffffff;
    dream::sh4::set_hooks(&h);
#ifdef ALPHA_NAOMI_GRAPHICS
    std::unique_ptr<alpha::naomi::FrameRenderer> graphics;
#endif
    try {
        // Development seed from the original board capture. Release NVRAM must
        // adopt an owner save and keep Free Play locked across load/write.
        const auto eeprom_path=std::string(argv[1])+"/../../oracle/naomi/jvs/initial_eeprom.bin";
        std::ifstream eeprom(eeprom_path,std::ios::binary|std::ios::ate);
        if(!eeprom||eeprom.tellg()!=128)throw std::runtime_error("verified original JVS EEPROM seed is missing");
        eeprom.seekg(0);eeprom.read(reinterpret_cast<char*>(jvs->eeprom.data()),128);
        if(!eeprom)throw std::runtime_error("short JVS EEPROM seed read");
        jvs->enforce_free_play();
        if(const auto* save=std::getenv("ALPHA_NAOMI_NVRAM")) {
            const auto initial=jvs->eeprom;
            alpha::naomi::load_eeprom(save,initial,*jvs);
        }
        // Deterministic controller-only test input. Never write guest memory or
        // inject coins/test/service switches; Free Play starts with Start alone.
        if(const auto* path=std::getenv("ALPHA_NAOMI_INPUT_SCRIPT")) {
            std::ifstream script(path);if(!script)throw std::runtime_error("NAOMI input script is missing");
            std::string line;
            while(std::getline(script,line)) {
                if(const auto comment=line.find('#');comment!=std::string::npos)line.resize(comment);
                std::istringstream fields(line);fields>>std::ws;if(fields.eof())continue;
                InputEvent event{};
                if(!(fields>>event.frame>>std::hex>>event.players[0]>>event.players[1])||
                    !(fields>>std::ws).eof()||event.frame>10000||
                    ((event.players[0]|event.players[1])&~0xbff0u)||input_events.size()>=1024||
                    (!input_events.empty()&&event.frame<=input_events.back().frame))
                    throw std::runtime_error("invalid NAOMI controller test event");
                input_events.push_back(event);
            }
        }
        // Read-only diagnosis of the two words tested by the game's original
        // reset predicate at 0x8c023ce8. No input or game state is overridden.
        if(std::getenv("ALPHA_NAOMI_WATCH_RESET")) {
            m.watch_lo=0x0c446910;m.watch_hi=0x0c4469ac;
            m.on_watch_write=[&](std::uint32_t address,std::uint32_t value,unsigned size) {
                const auto physical=address&0x1fffffffu;
                if(physical!=0x0c446910&&physical!=0x0c4469a8)return;
                std::fprintf(stderr,"RESET_INPUT_WRITE address=%08x value=%08x size=%u pc=%08x pr=%08x cycles=%llu\n",
                    address,value,size,c.pc,c.pr,(unsigned long long)c.cycles);
            };
        }
        if(const auto* limit=std::getenv("ALPHA_NAOMI_CYCLE_LIMIT")) {
            const auto requested=std::stoull(limit);
            if(requested<20000000||requested>20000000000ull)
                throw std::runtime_error("diagnostic cycle budget must be 20M..20G");
            h.limit=requested;
        }
#ifdef ALPHA_NAOMI_GRAPHICS
        const auto* graphics_output=std::getenv("ALPHA_NAOMI_GRAPHICS_OUTPUT");
        graphics=std::make_unique<alpha::naomi::FrameRenderer>(pvr,m,graphics_output?graphics_output:"");
        pvr.on_render=[&](const auto& stream){graphics->render(stream);};
#endif
        // Exact original BIOS sound handoff. This fixture is development-only;
        // it is not a release save format or a complete machine-state import.
        if(!cold_aica){
        const auto* soundPath=std::getenv("ALPHA_NAOMI_SOUND_ENTRY");
        if(!soundPath)throw std::runtime_error("verified original AICA handoff is missing");
        const auto sound=alpha::naomi::fixture::load(soundPath);
        std::copy(sound.aram.begin(),sound.aram.end(),m.aram());
        aica.restore_state(sound.state);
#ifndef ALPHA_NAOMI_REFERENCE
        aica.on_arm_release(); // Explicit bootstrap selection for an already running BIOS driver.
#endif
        // Original counter/gate, but a defined full-second initial deadline:
        // this capture does not contain the original scheduler's RTC phase.
        rtc.restore_state({sound.rtc,sound.rtc_write_enable,rtc.kSecond});
        if(aica.save_state()!=sound.state)
            throw std::runtime_error("original AICA handoff failed to restore exactly");
        }else{
            if(!aica.arm_in_reset())throw std::runtime_error("cold sound bootstrap is not held in reset");
            std::fprintf(stderr,"NATIVE_COLD_AICA reset=true original_sound_fixture=false bios_driver_allowed=false\n");
        }
        const auto *gamePath=std::getenv("ALPHA_NAOMI_GAME_IMAGE");
        if(!gamePath)throw std::runtime_error("original NAOMI cartridge image path is missing");
        std::ifstream cartridge(gamePath,std::ios::binary|std::ios::ate);
        if(!cartridge||cartridge.tellg()!=180355072)
            throw std::runtime_error("original NAOMI cartridge image size differs");
        cartridgeImage.resize(180355072);cartridge.seekg(0);
        if(!cartridge.read(reinterpret_cast<char*>(cartridgeImage.data()),cartridgeImage.size()))
            throw std::runtime_error("short original NAOMI cartridge read");
        g1.set_rom_image(cartridgeImage);
#ifndef ALPHA_NAOMI_NATIVE_SERVICES
        // Original owner-supplied BIOS, mapped read-only by DcMemory. The
        // game's own initializer copies its RAM services; do not preseed RAM.
        const auto biosPath=std::string(argv[1])+"/../firmware/bios.bin";
        std::ifstream bios(biosPath,std::ios::binary|std::ios::ate);
        if(!bios||bios.tellg()!=dream::mem::DcMemory::kBiosSize)
            throw std::runtime_error("verified NAOMI BIOS is missing");
        bios.seekg(0);
        if(!bios.read(reinterpret_cast<char*>(m.bios()),dream::mem::DcMemory::kBiosSize))
            throw std::runtime_error("short original BIOS read");
        // Only the two measured BIOS-prepared data payloads are restored for
        // this diagnostic profile. The original game still copies service CODE.
        // This is not a complete firmware state or a release NVRAM implementation.
        load(m,std::string(argv[1])+"/../firmware/service_data_0c01f000.bin",0x0c01f000,68);
        load(m,std::string(argv[1])+"/../firmware/service_data_0c01f100.bin",0x0c01f100,20);
#else
        std::fprintf(stderr,"NATIVE_SERVICES bios_file=false bios_memory_access=prohibited bios_code_in_ram=false cold_sound=true\n");
#endif
        load(m, std::string(argv[1]) + "/game_0_8c021000.bin", 0x8c021000, 0x400000);
        load(m, std::string(argv[1]) + "/game_1_8dd80000.bin", 0x8dd80000, 0x2000);
        if(const auto* capture=std::getenv("ALPHA_NAOMI_CAPTURE_RENDER")) {
            const auto render=std::stoull(capture);
            const auto* prefix=std::getenv("ALPHA_NAOMI_CAPTURE_PREFIX");
            if(!prefix||!render||render>10000)throw std::runtime_error("invalid render capture request");
            pvr.on_render=[&,render,path=std::string(prefix)](const std::vector<std::uint32_t>& stream) {
                if(pvr.renders!=render)return;
                auto write=[&](const char* suffix,const void* bytes,std::size_t count) {
                    std::ofstream file(path+suffix,std::ios::binary);
                    file.write(static_cast<const char*>(bytes),count);file.flush();
                    if(!file)throw std::runtime_error("render capture write failed");
                };
                write(".ta",stream.data(),stream.size()*sizeof(stream[0]));
                write(".vram",m.vram(),m.vram_size());
                write(".regs",pvr.reg_block(),0x2000);
                std::fprintf(stderr,"CAPTURE render=%llu cycle=%llu words=%zu prefix=%s\n",
                    (unsigned long long)render,(unsigned long long)c.cycles,stream.size(),path.c_str());
                throw std::runtime_error("render capture complete before rasterization");
            };
        }
        m.on_unmapped = [&](std::uint32_t address, unsigned size, bool write) {
            std::fprintf(stderr, "UNMAPPED address=%08x size=%u write=%u pc=%08x\n",
                         address, size, write, c.pc);
#if defined(__linux__)
            if (std::getenv("ALPHA_NAOMI_HOST_BACKTRACE")) {
                void* frames[64];
                const auto count=::backtrace(frames,64);
                ::backtrace_symbols_fd(frames,count,2);
            }
#endif
            throw std::runtime_error("unmapped hardware access");
        };
#ifdef ALPHA_NAOMI_REFERENCE
        dream::devinterp::Options options;
        options.call_translated = false;
        std::unordered_set<std::uint32_t> observed;
        if(std::getenv("ALPHA_NAOMI_TRACE_TARGETS")) {
            options.on_indirect=[&](std::uint32_t from,std::uint32_t target) {
                const auto physical=target&0x1fffffff;
                const bool mainCode=physical>=0x0c021000&&physical+128<=0x0c421000;
                const bool auxCode=physical>=0x0dd80000&&physical+128<=0x0dd82000;
                if((!mainCode&&!auxCode)||!observed.insert(physical).second)return;
                std::fprintf(stderr,"TRACE_TARGET from=%08x target=%08x bytes=",from,target);
                const auto *code=m.ram()+(physical&0x01ffffff);
                for(unsigned i=0;i<128;++i)std::fprintf(stderr,"%02x",code[i]);
                std::fputc('\n',stderr);
            };
            h.observe_indirect=options.on_indirect;
        }
        // A diagnostic boundary can stop at the same missing native target,
        // before executing it. Everything else, including BIOS code, is decoded.
        if(const auto *stop=std::getenv("ALPHA_NAOMI_REFERENCE_STOP")) {
            options.native_lo=std::stoul(stop,nullptr,0);
            options.native_hi=options.native_lo+2;
            // A native range alone does not stop the decoder: it only dispatches
            // registered targets. Register an explicit diagnostic boundary.
            const dream::sh4::FunctionEntry boundary{
                options.native_lo,
                +[](dream::sh4::Ctx&,dream::Memory&) {
                    throw std::runtime_error("reference target boundary");
                }, nullptr,0,0,nullptr};
            dream::sh4::register_functions(&boundary,1);
        }
        options.max_instructions = h.limit;
        dream::devinterp::Stats stats;
        c.pc = 0x8c021000;
        try { dream::devinterp::run(c, m, 0xffffffff, options, &stats); }
        catch (...) { interpreted = stats.instructions+h.exception_instructions; throw; }
        interpreted = stats.instructions+h.exception_instructions;
#else
        dream::sh4::run_guest(c, m, 0x8c021000);
#endif
        std::puts("guest returned");
    } catch (const std::exception& e) {
#ifdef ALPHA_NAOMI_GRAPHICS
        if(graphics)graphics->save();
#endif
#ifdef ALPHA_NAOMI_REFERENCE
        armObservation.save(armTrace);
#endif
        std::printf("STOP reason=%s pc=%08x cycles=%llu sp=%08x pr=%08x interpreted=%llu\n",
                    e.what(), c.pc, static_cast<unsigned long long>(c.cycles), c.r[15], c.pr,
                    static_cast<unsigned long long>(interpreted));
        for (unsigned i=0;i<16;++i) std::printf("r%u=%08x%c",i,c.r[i], i==15?'\n':' ');
        std::printf("AICA samples=%llu pc=%08x instructions=%llu compiled=%llu interpreted=%llu fiqs=%llu nonzero=%llu reset=%u\n",
            (unsigned long long)aica.samples,aica.arm.next_pc(),
            (unsigned long long)aica.arm.instructions,(unsigned long long)aica.arm.compiled_instructions,
            (unsigned long long)aica.arm.interpreted_instructions,(unsigned long long)aica.arm.fiqs,
            (unsigned long long)aica.mixer.nonzero_samples,aica.arm_in_reset());
        std::printf("GRAPHICS frames=%llu irq=%llu switches=%llu renders=%llu done=%llu chunks=%llu invalid=%llu list=%u holly=%08x/%08x/%08x masks=%08x/%08x/%08x\n",
            (unsigned long long)sys.spg.frames(),(unsigned long long)sys.interrupts_delivered,
            (unsigned long long)sys.task_switch_rtes,(unsigned long long)pvr.renders,
            (unsigned long long)pvr.renders_done,(unsigned long long)pvr.ta.chunks,
            (unsigned long long)pvr.ta.invalid,pvr.ta.current_list,
            sys.holly.istnrm,sys.holly.istext,sys.holly.isterr,
            sys.holly.iml2nrm,sys.holly.iml4nrm,sys.holly.iml6nrm);
        for(unsigned i=0;i<5;++i)std::printf("TA_LIST %u ends=%llu vertices=%llu sprites=%llu polygons=%llu\n",i,
            (unsigned long long)pvr.ta.lists[i].ends,(unsigned long long)pvr.ta.lists[i].vertices,
            (unsigned long long)pvr.ta.lists[i].sprites,(unsigned long long)pvr.ta.lists[i].polygons);
        std::printf("RENDER_CONTEXT selected=%08x words=%llu missing=%llu\n",pvr.last_render_context,
            (unsigned long long)pvr.rendered_words,(unsigned long long)pvr.missing_render_contexts);
        std::printf("MAPLE transfers=%llu frames=%llu no_device=%llu reset_words=%08x/%08x\n",
            (unsigned long long)maple.transfers,(unsigned long long)maple.frames,
            (unsigned long long)maple.no_device,m.read32(0x8c446910),m.read32(0x8c4469a8));
        std::printf("JVS requests=%llu digital_reads=%llu eeprom_writes=%llu free_play=%u/%u\n",
            (unsigned long long)jvs->requests,(unsigned long long)jvs->digital_reads,
            (unsigned long long)jvs->eeprom_writes,jvs->eeprom[9]==26,jvs->eeprom[27]==26);
        if (argc == 3) {
            auto dump = [&](const char* suffix, const void* bytes, std::size_t size) {
                std::ofstream f(std::string(argv[2]) + suffix, std::ios::binary);
                if (!f.write(reinterpret_cast<const char*>(bytes), size))
                    throw std::runtime_error("diagnostic snapshot write failed");
            };
            dump(".context", &c, sizeof c);
            dump(".ram", m.ram(), m.ram_size());
            dump(".vram", m.vram(), m.vram_size());
            dump(".aram", m.aram(), m.aram_size());
            const auto sound=alpha::naomi::fixture::execution_words(aica.save_state());
            dump(".aica",sound.data(),sound.size()*sizeof(sound[0]));
            const auto clock=rtc.save_state();
            const std::uint32_t rtcWords[]={0x52544331,clock.counter,clock.write_enable,
                static_cast<std::uint32_t>(clock.cycles_to_tick)};
            dump(".rtc",rtcWords,sizeof rtcWords);
            // Non-timed DMA state supplements RAM/register comparisons. Timer
            // deadlines remain separate because native cycles are estimates.
            std::vector<std::uint32_t> dma{0x444d4131};
            for(unsigned off=0;off<0x100;off+=4)dma.push_back(g2.read(g2.kBase+off,4));
            for(unsigned off=0;off<=24;off+=4)dma.push_back(pvrDma.read(pvrDma.kBase+off,4));
            for(unsigned off=0;off<=0x40;off+=4)dma.push_back(dmac.read(dmac.kBase+off,4));
            dma.push_back(dmaMasks.disable_writes);
            dump(".dma",dma.data(),dma.size()*sizeof(dma[0]));
            std::vector<std::uint32_t> storage{0x47315331};
            for(unsigned off : {4u,8u,12u,20u,24u,0xb0u,0xf4u,0xf8u})
                storage.push_back(g1.read(g1.kBase+off,4));
            storage.push_back(g1.rom_offset);
            for(unsigned off : {0u,4u,20u})storage.push_back(cart.read(cart.kBase+off,2));
            for(auto count : {g1.transfers,g1.bytes,g1.cancellations,cart.rom_reads,cart.ignored_rom_writes}) {
                storage.push_back(count);storage.push_back(count>>32);
            }
            dump(".g1",storage.data(),storage.size()*sizeof(storage[0]));
        }
        return 1;
    }
}
