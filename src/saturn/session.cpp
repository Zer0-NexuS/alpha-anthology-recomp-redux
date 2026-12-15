#include "session.h"
#include "../crash_report.h"
#include "../anthology_timing.h"
#include <array>
#include <algorithm>
#include <memory>
#include <stdexcept>
#include <cstdio>
#include <ctime>
#include "startup_trace.h"
#include "core_budget.h"
#ifdef ALPHA_SATURN_D3D11
#include "gpu_capture.h"
#endif
namespace alpha::saturn {
namespace {
std::string utf8(const std::filesystem::path& path){auto s=path.u8string();return {reinterpret_cast<const char*>(s.data()),s.size()};}
#ifdef ALPHA_SATURN_D3D11
std::uint64_t threadCpuNs(){
#ifdef _WIN32
 FILETIME created,exited,kernel,user;if(!GetThreadTimes(GetCurrentThread(),&created,&exited,&kernel,&user))return 0;
 ULARGE_INTEGER k{},u{};k.LowPart=kernel.dwLowDateTime;k.HighPart=kernel.dwHighDateTime;u.LowPart=user.dwLowDateTime;u.HighPart=user.dwHighDateTime;return (k.QuadPart+u.QuadPart)*100;
#else
 timespec t{};if(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t))return 0;return std::uint64_t(t.tv_sec)*1000000000u+t.tv_nsec;
#endif
}
#endif
}
Session::Session(SessionConfig config):config_(std::move(config)),pause_(config_.startPaused),maxMeter_(config_.maxMeter),width_(config_.width){
    if(width_!=384&&width_!=512)throw std::invalid_argument("Invalid Saturn canvas width");
    if(config_.save.empty())throw std::invalid_argument("Saturn save path is required");
    for(std::size_t i=1;i<config_.script.size();++i)if(config_.script[i].cycles<config_.script[i-1].cycles)throw std::invalid_argument("Saturn input script is not sorted");
    worker_=std::thread([this]{run();});
}
Session::~Session(){stop();
#ifdef ALPHA_SATURN_D3D11
 {std::lock_guard lock(mutex_);abandonGpu_=true;}wake_.notify_all();
#endif
 if(worker_.joinable())worker_.join();}
#ifdef ALPHA_SATURN_D3D11
int Session::dispatchGpu(GpuFrame& frame){
 alpha_saturn_startup_stage("GPU job preparation");
 auto job=std::make_shared<GpuJob>();job->frame=std::move(frame);std::unique_lock lock(mutex_);
 if(abandonGpu_)return 0;if(!gpuError_.empty())throw std::runtime_error(gpuError_);if(gpuPending_)throw std::runtime_error("GPU submission ordering fault");gpuPending_=job;wake_.notify_all();
 alpha_saturn_startup_stage("GPU submit wait");auto waitBegin=std::chrono::steady_clock::now();wake_.wait(lock,[&]{return job->completed||abandonGpu_;});gpuWaitNs_+=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-waitBegin).count();alpha_saturn_startup_stage("GPU submit completed");if(abandonGpu_)return 0;
 if(!job->error.empty())throw std::runtime_error(job->error);frame.feedback=std::move(job->frame.feedback);return 1;
}
std::shared_ptr<Session::GpuJob> Session::gpuJob(){
 std::shared_ptr<GpuJob> job;{
  std::lock_guard lock(mutex_);if(gpuActive_||!gpuPending_)return {};
  job=gpuActive_=std::move(gpuPending_);
  // All command/material inputs are immutable copies. Run the next guest
  // field while the render side prepares this one. Actual guest framebuffer
  // reads retain the hard completion barrier and exact ordered feedback.
  if(!job->frame.readback)job->completed=true;
 }wake_.notify_all();return job;
}
void Session::waitGpuWake(std::chrono::milliseconds bound){std::unique_lock lock(mutex_);wake_.wait_for(lock,bound,[&]{return gpuPending_||state_.done||stop_;});}
std::uint64_t Session::pendingGpuField(){std::lock_guard lock(mutex_);return gpuPending_?gpuPending_->frame.field:0;}
void Session::completeGpu(const std::shared_ptr<GpuJob>& job,std::string error){
 {std::lock_guard lock(mutex_);if(gpuActive_!=job)throw std::runtime_error("GPU completion ordering fault");job->error=std::move(error);if(!job->error.empty())gpuError_=job->error;job->completed=true;gpuActive_.reset();}wake_.notify_all();
}
#endif
void Session::controls(std::uint16_t p1,std::uint16_t p2){std::lock_guard lock(mutex_);pads_[0]=p1;pads_[1]=p2;}
void Session::pause(bool p){{std::lock_guard lock(mutex_);pause_=p;}deadlineWait_.notify();wake_.notify_all();}
void Session::screen(unsigned width){if(width!=384&&width!=512)throw std::invalid_argument("Invalid Saturn canvas width");{std::lock_guard lock(mutex_);width_=width;}deadlineWait_.notify();wake_.notify_all();}
void Session::maxMeter(bool enabled){
    {std::lock_guard lock(mutex_);maxMeter_=enabled;}
    deadlineWait_.notify();
    wake_.notify_all();
}
void Session::stop(){{std::lock_guard lock(mutex_);stop_=true;}deadlineWait_.notify();wake_.notify_all();}
Snapshot Session::snapshot(std::uint64_t after){
    std::lock_guard lock(mutex_);Snapshot out;out.machine=state_.machine;out.generation=state_.generation;
    out.width=state_.width;out.height=state_.height;out.ready=state_.ready;out.paused=state_.paused;
    out.saving=state_.saving;out.done=state_.done;out.error=state_.error;
    out.preparing=state_.preparing;out.preparationProgress=state_.preparationProgress;out.preparationLabel=state_.preparationLabel;
    if(out.generation!=after)out.pixels=state_.pixels;return out;
}
void Session::run()noexcept{
    try{
        coreRole(1,"ordered-game-and-sound-execution");
#ifdef _WIN32
        ULONG reserve=65536;SetThreadStackGuarantee(&reserve);
#endif
        alpha_saturn_startup_stage("native runtime creation");
        std::array<char,256> error{};
        auto disc=utf8(config_.disc);
        auto translation=utf8(config_.translation),verification=utf8(config_.translationCache);
        if(!config_.translationCache.empty())std::filesystem::create_directories(config_.translationCache.parent_path());
        alpha_saturn_runtime_options options{};options.translation_path=translation.c_str();options.translation_verification_cache=verification.c_str();options.progress_user=this;
        options.progress=[](void *user,unsigned value,const char *label){auto *self=static_cast<Session*>(user);alpha_saturn_startup_stage("English translation verification");std::lock_guard lock(self->mutex_);self->state_.preparationProgress=value;self->state_.preparationLabel=label;};
        std::unique_ptr<alpha_saturn_runtime,decltype(&alpha_saturn_destroy)> runtime(alpha_saturn_create_with_options(disc.c_str(),nullptr,&options,error.data(),error.size()),alpha_saturn_destroy);
        if(!runtime)throw std::runtime_error(error.data());
        alpha_saturn_startup_stage("native runtime created");
        auto require=[&](int ok){if(!ok)throw std::runtime_error(alpha_saturn_error(runtime.get()));};
        alpha_saturn_startup_stage("backup load");BackupStore store(config_.save);Backup backup{};require(alpha_saturn_backup_read(runtime.get(),backup.data(),backup.size()));
        if(store.load(backup))require(alpha_saturn_backup_write(runtime.get(),backup.data(),backup.size()));
        StableBackup stable(backup);unsigned configuredWidth=config_.width;require(alpha_saturn_screen(runtime.get(),configuredWidth));
        bool configuredMeter=config_.maxMeter;
        require(alpha_saturn_max_meter(runtime.get(),configuredMeter));
#ifdef ALPHA_SATURN_D3D11
        require(alpha_saturn_gpu_configure(runtime.get(),this,[](void *u,void *f)->int{return static_cast<Session*>(u)->dispatchGpu(*static_cast<GpuFrame*>(f));}));
#endif
        alpha_saturn_status status{};std::vector<std::uint32_t> pixels(512*224);std::array<std::int16_t,4096> audio{};
        std::size_t scriptIndex=0;std::uint16_t scripted[2]{};
        // Owner-required host cadence; original CPU/device cycle accounting
        // stays inside the native step. VSync is independent presentation.
        const auto fieldTime=std::chrono::nanoseconds(alpha::gameTimeNs(1));
#ifdef _WIN32
        std::fprintf(stderr,"SATURN_FRAME_CLOCK timer=win32_high_resolution_waitable target_hz=%.6f interruptible=true simulation_clock_unchanged=true\n",alpha::gameRateHz);
#endif
        auto epoch=std::chrono::steady_clock::now(),deadline=epoch;std::uint64_t pacedFrames=0;
        {std::lock_guard lock(mutex_);state_.ready=true;state_.preparing=false;state_.paused=pause_;alpha_saturn_get_status(runtime.get(),&state_.machine);}
#ifdef ALPHA_SATURN_D3D11
        std::uint64_t profileCpuStart=threadCpuNs(),profileWall=0,profileWait=0,profileMaxWall=0;unsigned profileCount=0;
#endif
        for(;;){
            alpha_saturn_startup_stage("field input");
            std::uint16_t pads[2];unsigned requestedWidth;bool stopping=false,requestedMeter=false;
            {
                std::unique_lock lock(mutex_);state_.paused=pause_;
                if(pause_)alpha_saturn_startup_stage("paused");
                wake_.wait(lock,[&]{return stop_||!pause_||width_!=configuredWidth||maxMeter_!=configuredMeter;});
                stopping=stop_;requestedWidth=width_;requestedMeter=maxMeter_;pads[0]=pads_[0];pads[1]=pads_[1];
            }
            if(requestedWidth!=configuredWidth){require(alpha_saturn_screen(runtime.get(),requestedWidth));configuredWidth=requestedWidth;}
            if(requestedMeter!=configuredMeter){require(alpha_saturn_max_meter(runtime.get(),requestedMeter));configuredMeter=requestedMeter;}
            if(stopping)break;
            {std::lock_guard lock(mutex_);if(pause_){epoch=deadline=std::chrono::steady_clock::now();pacedFrames=0;continue;}state_.paused=false;}
            if(config_.audioHasRoom&&!config_.audioHasRoom()){
                std::unique_lock lock(mutex_);
                wake_.wait_for(lock,std::chrono::milliseconds(2),[&]{return stop_||pause_||width_!=configuredWidth;});
                continue;
            }
#ifdef ALPHA_SATURN_D3D11
            const auto profileBegin=std::chrono::steady_clock::now();const auto queueBegin=gpuWaitNs_;
#endif
            alpha_saturn_get_status(runtime.get(),&status);
            while(scriptIndex<config_.script.size()&&config_.script[scriptIndex].cycles<=status.machine_cycles){auto item=config_.script[scriptIndex++];scripted[0]=item.p1;scripted[1]=item.p2;}
            if(!config_.script.empty()){pads[0]=scripted[0];pads[1]=scripted[1];}
            alpha::crash::step("native Saturn field",status.fields,status.master_pc,pads[0],pads[1]);
            alpha_saturn_startup_stage("native field execution");require(alpha_saturn_pad(runtime.get(),0,pads[0]));require(alpha_saturn_pad(runtime.get(),1,pads[1]));
            int present=1;
            if(config_.paced&&config_.audio)require(alpha_saturn_step_paced(runtime.get(),&present));
            else require(alpha_saturn_step(runtime.get()));
            alpha_saturn_get_status(runtime.get(),&status);
            std::size_t samples;while((samples=alpha_saturn_audio(runtime.get(),audio.data(),audio.size()/2)))if(config_.audio)config_.audio(audio.data(),samples);
            int width=0,height=0;
#ifdef ALPHA_SATURN_D3D11
            if(present)require(alpha_saturn_gpu_present(runtime.get()));
            width=int(configuredWidth);height=224;
            const auto wall=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-profileBegin).count();
            const auto waited=gpuWaitNs_-queueBegin;profileWait+=waited;profileWall+=wall;profileMaxWall=std::max(profileMaxWall,std::uint64_t(wall));
            if(wall>fieldTime.count())std::fprintf(stderr,"SATURN_FIELD_SPIKE field=%llu scene_key=%08x active_wall_ms=%.6f gpu_job_ack_wait_ms=%.6f gpu_kernel_time_measured=false\n",(unsigned long long)status.fields,alpha_saturn_scene_key(runtime.get()),double(wall)/1e6,double(waited)/1e6);
            // GetThreadTimes is coarse on Windows. Subtract once across the
            // entire sample window; per-field subtraction lost accounting
            // updates at context switches and misleadingly reported zero CPU.
            if(++profileCount==300){const auto cpuNow=threadCpuNs();std::fprintf(stderr,"SATURN_WORKER_TIMING samples=%u scene_key=%08x mean_thread_cpu_ms=%.6f max_active_wall_ms=%.6f mean_wall_without_ack_ms=%.6f mean_gpu_job_ack_wait_ms=%.6f cpu_accounting=whole_window gpu_kernel_time_measured=false\n",profileCount,alpha_saturn_scene_key(runtime.get()),double(cpuNow-profileCpuStart)/profileCount/1e6,double(profileMaxWall)/1e6,double(profileWall-profileWait)/profileCount/1e6,double(profileWait)/profileCount/1e6);profileCpuStart=cpuNow;profileWall=profileWait=profileMaxWall=0;profileCount=0;}
#else
            if(present)require(alpha_saturn_frame(runtime.get(),pixels.data(),pixels.size(),&width,&height));
#endif
            require(alpha_saturn_backup_read(runtime.get(),backup.data(),backup.size()));
            if(stable.observe(backup)){store.commit(stable.image());stable.committed();}
            {std::lock_guard lock(mutex_);state_.machine=status;state_.saving=stable.pending();
            if(present){state_.width=width;state_.height=height;
#ifndef ALPHA_SATURN_D3D11
            state_.pixels.assign(pixels.begin(),pixels.begin()+std::size_t(width)*height);
#endif
            ++state_.generation;}}
            if(config_.stopCycles&&status.machine_cycles>=config_.stopCycles)break;
            if(config_.paced){
                deadline=epoch+std::chrono::nanoseconds(alpha::gameTimeNs(++pacedFrames));const auto now=std::chrono::steady_clock::now();if(now-deadline>fieldTime*2){epoch=deadline=now;pacedFrames=0;}
                std::unique_lock lock(mutex_);deadlineWait_.wait(lock,wake_,deadline,[&]{return stop_||pause_||width_!=configuredWidth;});
            }
        }
        // Never replace a save with a transient guest write. At shutdown let
        // the original save routine settle with neutral controls, within a
        // bounded budget; preserve the last committed generation on failure.
        for(unsigned n=0;stable.pending()&&n<600;++n){
            require(alpha_saturn_pad(runtime.get(),0,0));require(alpha_saturn_pad(runtime.get(),1,0));require(alpha_saturn_step(runtime.get()));
            while(alpha_saturn_audio(runtime.get(),audio.data(),audio.size()/2)){}
            require(alpha_saturn_backup_read(runtime.get(),backup.data(),backup.size()));
            if(stable.observe(backup)){store.commit(stable.image());stable.committed();}
        }
        if(stable.pending())throw std::runtime_error("Saturn save did not finish; the last completed save was preserved");
        std::lock_guard lock(mutex_);state_.saving=false;state_.done=true;
    }catch(const std::exception& e){alpha::crash::report(e.what());std::lock_guard lock(mutex_);state_.error=e.what();state_.done=true;}
    catch(...){alpha::crash::report("Unknown Saturn worker exception");std::lock_guard lock(mutex_);state_.error="Unknown Saturn worker exception";state_.done=true;}
}
}
