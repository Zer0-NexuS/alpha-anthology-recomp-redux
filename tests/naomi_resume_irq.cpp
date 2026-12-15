// Execute generated SH4 code, forcing a task-switching interrupt precisely
// when resuming after a prologue. This must not execute the prologue twice.
#include <cstdio>
#include <stdexcept>
#include "dream/runtime/mem/dc_memory.h"
#include "dream/runtime/sh4/abi.h"

using namespace dream::sh4;
constexpr unsigned entry=0x8c010000, continuation=entry+8, stack=0x8c100000;
struct Irq final : Hooks {
    unsigned observed=0, polls=0;
    void on_poll(Ctx& c,dream::Memory& m) override {
        observed=c.pc; ++polls;
        c.next_event=~std::uint64_t{0};
        // Models the non-local transfer produced by a task-switching IRQ/RTE.
        nonlocal_return(c,m,c.pc);
    }
    void on_trapa(Ctx&,dream::Memory&,unsigned) override {throw std::runtime_error("unexpected trap");}
    void on_rte(Ctx&,dream::Memory&) override {throw std::runtime_error("unexpected RTE");}
    void on_untranslated(Ctx&,dream::Memory&,unsigned) override {throw std::runtime_error("missing generated code");}
};
void start_resume(Ctx& c,dream::Memory& m) {resume_at(c,m,continuation);}
int main() {
    dream::mem::DcMemory memory;
    Irq irq;set_hooks(&irq);
    Ctx c{};c.pr=0xffffffff;c.r[15]=stack-4;c.r[4]=42;c.next_event=0;
    run_guest(c,memory,&start_resume);
    if(irq.observed!=continuation||irq.polls!=1||c.r[15]!=stack||c.r[4]!=43) {
        std::fprintf(stderr,"FAIL resume IRQ: pc=%08x polls=%u sp=%08x r4=%u\n",
                     irq.observed,irq.polls,c.r[15],c.r[4]);return 1;
    }
    irq.observed=irq.polls=0;c={};c.pr=0xffffffff;c.r[15]=stack;c.next_event=0;
    run_guest(c,memory,entry);
    if(irq.observed!=entry||irq.polls!=1||c.r[15]!=stack||c.r[4]!=8) {
        std::fprintf(stderr,"FAIL regular-entry IRQ\n");return 1;
    }
    set_hooks(nullptr);
    std::puts("PASS generated SH4 resume and regular-entry IRQ transfers (8 checks)");
}
