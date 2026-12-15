// Bounded, local diagnostics shared by the collection and native MAX hosts.
#pragma once
#include <algorithm>
#include <array>
#include <csignal>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <string>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <io.h>
#else
#include <unistd.h>
#include <ucontext.h>
#endif

namespace alpha::crash {
inline std::filesystem::path currentPath;
inline char componentName[48]="AlphaAnthology";
inline char gameName[48]="startup";
inline const char *phase="startup";
inline uint64_t tick=0;
inline uint32_t guestPC=0,p1=0,p2=0;
inline bool initialized=false,cleanExit=false;
inline volatile std::sig_atomic_t handling=0;

inline void raw(const char *data,size_t size) noexcept {
    if(!initialized)return;
#ifdef _WIN32
    const int fd=_fileno(stderr);
    while(size){int n=_write(fd,data,unsigned(size));if(n<=0)break;data+=n;size-=size_t(n);}
#else
    const int fd=fileno(stderr);
    while(size){const auto n=::write(fd,data,size);if(n<0&&errno==EINTR)continue;if(n<=0)break;data+=n;size-=size_t(n);}
#endif
}
inline void context(const char *kind,const char *message=nullptr) noexcept {
    char out[2048];const int n=std::snprintf(out,sizeof out,
        "%s component=%s game=%s phase=%s tick=%llu guest_pc=%08X pads=%08X,%08X%s%.1200s\n",
        kind,componentName,gameName,phase,(unsigned long long)tick,guestPC,p1,p2,
        message?" message=":"",message?message:"");
    if(n>0)raw(out,std::min(size_t(n),sizeof out-1));
}
inline void select(const char *game,const char *stage) noexcept {
    std::snprintf(gameName,sizeof gameName,"%.47s",game);phase=stage;tick=0;guestPC=0;p1=p2=0;
    context("GAME");
}
inline void step(const char *stage,uint64_t frame,uint32_t pc,uint32_t first=0,uint32_t second=0) noexcept {
    phase=stage;tick=frame;guestPC=pc;p1=first;p2=second;
    if(frame%120==0)context("CHECKPOINT");
}
inline void report(const char *message) noexcept { context("ERROR",message); }
inline void finish() noexcept {cleanExit=true;context("EXIT_OK");}
inline void atExit() noexcept {if(initialized&&!cleanExit)context("EXIT_UNEXPECTED");}
inline void terminate() noexcept {
    try{if(auto e=std::current_exception())std::rethrow_exception(e);}
    catch(const std::exception &e){report(e.what());}
    catch(...){report("unhandled non-standard C++ exception");}
    context("TERMINATE");std::_Exit(71);
}
#ifdef _WIN32
inline void windowsAbort(int signal) noexcept {
    context("CRT_ABORT");std::_Exit(128+signal);
}
inline LONG WINAPI windowsFault(EXCEPTION_POINTERS *fault) noexcept {
    if(handling)return EXCEPTION_EXECUTE_HANDLER;handling=1;
    context("WINDOWS_EXCEPTION");char out[1024];const auto *r=fault->ExceptionRecord;
    const auto base=reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    const int n=std::snprintf(out,sizeof out,
        "exception_code=%08lX fault_address=%p image_base=%llX image_offset=%llX rip=%llX rsp=%llX rbp=%llX\n",
        r->ExceptionCode,r->ExceptionAddress,(unsigned long long)base,
        (unsigned long long)(reinterpret_cast<uintptr_t>(r->ExceptionAddress)-base),
        (unsigned long long)fault->ContextRecord->Rip,(unsigned long long)fault->ContextRecord->Rsp,
        (unsigned long long)fault->ContextRecord->Rbp);
    if(n>0)raw(out,std::min(size_t(n),sizeof out-1));
    for(DWORD i=0;i<r->NumberParameters&&i<EXCEPTION_MAXIMUM_PARAMETERS;++i){
        const int count=std::snprintf(out,sizeof out,"exception_parameter_%lu=%llX\n",i,(unsigned long long)r->ExceptionInformation[i]);
        if(count>0)raw(out,std::min(size_t(count),sizeof out-1));
    }
    return EXCEPTION_EXECUTE_HANDLER;
}
#else
alignas(16) inline std::array<unsigned char,65536> signalStack{};
inline void signalFault(int signal,siginfo_t *info,void *contextData) noexcept {
    if(handling)std::_Exit(128+signal);handling=1;
    context("NATIVE_SIGNAL");char out[512];uintptr_t instruction=0,stack=0;
#if defined(__x86_64__) && defined(REG_RIP)
    const auto *machine=static_cast<const ucontext_t*>(contextData);
    instruction=uintptr_t(machine->uc_mcontext.gregs[REG_RIP]);stack=uintptr_t(machine->uc_mcontext.gregs[REG_RSP]);
#else
    (void)contextData;
#endif
    const int n=std::snprintf(out,sizeof out,"signal=%d fault_address=%p instruction=%llX stack=%llX\n",signal,
        info?info->si_addr:nullptr,(unsigned long long)instruction,(unsigned long long)stack);
    if(n>0)raw(out,std::min(size_t(n),sizeof out-1));std::_Exit(128+signal);
}
#endif
inline bool initialize(const char *executable,const char *component) noexcept {
    if(initialized)return true;
    std::snprintf(componentName,sizeof componentName,"%.47s",component);
    try{
        std::filesystem::path directory;
        if(const char *overridePath=std::getenv("ALPHA_LOG_DIR"))directory=std::filesystem::path(reinterpret_cast<const char8_t*>(overridePath));
        else {
#ifdef _WIN32
            std::array<wchar_t,32768> path{};const auto n=GetModuleFileNameW(nullptr,path.data(),DWORD(path.size()));
            if(!n||n>=path.size())return false;directory=std::filesystem::path(path.data()).parent_path()/"logs";
#else
            directory=std::filesystem::absolute(executable).parent_path()/"logs";
#endif
        }
        std::error_code error;std::filesystem::create_directories(directory,error);
        if(error){directory=std::filesystem::temp_directory_path()/"AlphaAnthology-logs";std::filesystem::create_directories(directory);}
        currentPath=directory/(std::string(componentName)+".log");auto previous=directory/(std::string(componentName)+"-previous.log");
        std::filesystem::remove(previous,error);error.clear();
        if(std::filesystem::exists(currentPath))std::filesystem::rename(currentPath,previous,error);
#ifdef _WIN32
        FILE *file=_wfreopen(currentPath.c_str(),L"wb",stderr);
#else
        FILE *file=std::freopen(currentPath.c_str(),"wb",stderr);
#endif
        if(!file)return false;std::setvbuf(stderr,nullptr,_IONBF,0);initialized=true;
#ifndef ALPHA_LOG_BUILD
#define ALPHA_LOG_BUILD "Beta-01"
#endif
        std::fprintf(stderr,"ALPHA_ANTHOLOGY_LOG format=1 build=%s component=%s pointer_bits=%zu\n",ALPHA_LOG_BUILD,componentName,sizeof(void*)*8);
        std::set_terminate(terminate);std::atexit(atExit);
#ifdef _WIN32
        ULONG reserve=65536;SetThreadStackGuarantee(&reserve);SetUnhandledExceptionFilter(windowsFault);
        std::signal(SIGABRT,windowsAbort);
        SYSTEM_INFO system{};GetSystemInfo(&system);std::fprintf(stderr,"windows_processors=%lu\n",system.dwNumberOfProcessors);
#else
        stack_t alternate{};alternate.ss_sp=signalStack.data();alternate.ss_size=signalStack.size();
        if(sigaltstack(&alternate,nullptr)==0){
            struct sigaction action{};action.sa_sigaction=signalFault;sigemptyset(&action.sa_mask);action.sa_flags=SA_SIGINFO|SA_ONSTACK;
            for(int signal:{SIGSEGV,SIGBUS,SIGILL,SIGFPE,SIGABRT})sigaction(signal,&action,nullptr);
        }
#endif
        context("START");return true;
    }catch(...){return false;}
}
} // namespace alpha::crash
