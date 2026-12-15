#include "startup_trace.h"
#if defined(_WIN32) && defined(ALPHA_SATURN_GPU_DIAGNOSTIC)
#include "../crash_report.h"
#include <dbghelp.h>
#include <atomic>
#include <chrono>
#include <thread>
#include <cstring>
namespace {
const ULONGLONG processStart=GetTickCount64();
std::atomic<const char*> mainPhase{"startup"},workerPhase{"not started"};
std::atomic<ULONGLONG> mainBeat{0},workerBeat{0};std::atomic<DWORD> mainId{0},workerId{0};
std::atomic<unsigned> mainLogs{0},workerLogs{0};
void threadContext(DWORD id,const char *label){
 if(!id)return;HANDLE thread=OpenThread(THREAD_SUSPEND_RESUME|THREAD_GET_CONTEXT|THREAD_QUERY_INFORMATION,FALSE,id);if(!thread)return;
 CONTEXT c{};c.ContextFlags=CONTEXT_CONTROL;BOOL captured=FALSE;
 if(SuspendThread(thread)!=DWORD(-1)){captured=GetThreadContext(thread,&c);ResumeThread(thread);}CloseHandle(thread);
 char message[320];int n=std::snprintf(message,sizeof(message),"HANG_THREAD role=%s id=%lu captured=%d rip=%llx rsp=%llx image_base=%llx\n",label,(unsigned long)id,int(captured),(unsigned long long)c.Rip,(unsigned long long)c.Rsp,(unsigned long long)reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)));if(n>0)alpha::crash::raw(message,std::min(size_t(n),sizeof(message)-1));
}
void dump(){
 char message[512];int n=std::snprintf(message,sizeof(message),"WATCHDOG_STALL main_stage=%s worker_stage=%s main_age_ms=%llu worker_age_ms=%llu\n",mainPhase.load(),workerPhase.load(),(unsigned long long)(GetTickCount64()-mainBeat.load()),(unsigned long long)(GetTickCount64()-workerBeat.load()));if(n>0)alpha::crash::raw(message,std::min(size_t(n),sizeof(message)-1));
 threadContext(mainId.load(),"main");threadContext(workerId.load(),"game");
 const auto path=alpha::crash::currentPath.parent_path()/"AlphaSaturnGPU-hang.dmp";HANDLE file=CreateFileW(path.c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);BOOL ok=FALSE;DWORD error=0;
 if(file!=INVALID_HANDLE_VALUE){auto flags=static_cast<MINIDUMP_TYPE>(MiniDumpWithThreadInfo|MiniDumpWithUnloadedModules);ok=MiniDumpWriteDump(GetCurrentProcess(),GetCurrentProcessId(),file,flags,nullptr,nullptr,nullptr);error=ok?0:GetLastError();CloseHandle(file);}else error=GetLastError();
 n=std::snprintf(message,sizeof(message),"WATCHDOG_DUMP written=%d error=%lu filename=AlphaSaturnGPU-hang.dmp\n",int(ok),(unsigned long)error);if(n>0)alpha::crash::raw(message,std::min(size_t(n),sizeof(message)-1));
}
}
extern "C" void alpha_saturn_startup_stage(const char *label){
 workerId=GetCurrentThreadId();workerBeat=GetTickCount64();auto old=workerPhase.exchange(label);if(old!=label&&workerLogs.fetch_add(1)<64)std::fprintf(stderr,"SATURN_WORKER_STAGE elapsed_ms=%llu %s\n",(unsigned long long)(GetTickCount64()-processStart),label);
}
namespace alpha::saturn::startup {
void mainStage(const char *label){mainBeat=GetTickCount64();auto old=mainPhase.exchange(label);if(old!=label&&mainLogs.fetch_add(1)<64)std::fprintf(stderr,"SATURN_MAIN_STAGE elapsed_ms=%llu %s\n",(unsigned long long)(GetTickCount64()-processStart),label);}
struct Watchdog::Impl {
 std::atomic<bool> done{false};std::thread worker;
 Impl(){mainId=GetCurrentThreadId();mainBeat=workerBeat=GetTickCount64();worker=std::thread([this]{bool latched=false;while(!done){std::this_thread::sleep_for(std::chrono::milliseconds(250));if(done)break;const auto now=GetTickCount64();bool waiting=std::strcmp(mainPhase.load(),"error dialog")==0||std::strcmp(mainPhase.load(),"game file dialog")==0;bool mainStall=!waiting&&now-mainBeat.load()>10000;bool workerStall=!waiting&&workerId.load()&&now-workerBeat.load()>20000&&std::strcmp(workerPhase.load(),"paused");if((mainStall||workerStall)&&!latched){latched=true;dump();}else if(!mainStall&&!workerStall)latched=false;}});}
 ~Impl(){done=true;if(worker.joinable())worker.join();}
};
Watchdog::Watchdog():impl_(std::make_unique<Impl>()){}
Watchdog::~Watchdog()=default;
}
#endif
