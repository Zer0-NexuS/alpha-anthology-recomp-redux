#pragma once
#include "runtime.h"
#include "backup_store.h"
#include "frame_deadline.h"
#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>
#ifdef ALPHA_SATURN_D3D11
#include "gpu_frame.h"
#include <memory>
#endif
namespace alpha::saturn {
struct ScriptInput{std::uint64_t cycles;std::uint16_t p1,p2;};
struct SessionConfig {
    std::filesystem::path disc,save,translation,translationCache;
    unsigned width=512;
    bool paced=true,startPaused=false;
    std::uint64_t stopCycles=0;
    std::vector<ScriptInput> script;
    std::function<void(const std::int16_t*,std::size_t)> audio;
    std::function<bool()> audioHasRoom;
    bool maxMeter=false;
};
struct Snapshot {
    std::vector<std::uint32_t> pixels;
    alpha_saturn_status machine{};
    std::uint64_t generation=0;
    int width=0,height=0;
    bool ready=false,paused=false,saving=false,done=false;
    bool preparing=true;
    unsigned preparationProgress=0;
    std::string preparationLabel="Starting game";
    std::string error;
};
/* The worker is the sole owner of guest memory, render state and backup RAM.
 * SDL's event/render thread sees immutable copies, including during hidden
 * original initialization; a slow game field cannot freeze host UI input. */
class Session {
    SessionConfig config_;
    std::mutex mutex_;
    std::condition_variable wake_;
    Snapshot state_;
    FrameDeadline deadlineWait_;
    std::thread worker_;
    bool stop_=false,pause_=false,maxMeter_=false;
    unsigned width_=512;
    std::uint16_t pads_[2]{};
#ifdef ALPHA_SATURN_D3D11
public:
    struct GpuJob {GpuFrame frame;bool completed=false;std::string error;};
private:
    std::shared_ptr<GpuJob> gpuPending_,gpuActive_;
    std::string gpuError_;
    bool abandonGpu_=false;
    std::uint64_t gpuWaitNs_=0;
    int dispatchGpu(GpuFrame&);
#endif
    void run()noexcept;
public:
    explicit Session(SessionConfig);
    ~Session();
    Session(const Session&)=delete;
    void controls(std::uint16_t,std::uint16_t);
    void pause(bool);
    void screen(unsigned);
    void maxMeter(bool);
    void stop();
    Snapshot snapshot(std::uint64_t afterGeneration=0);
    std::thread::id executionThreadId()const{return worker_.get_id();}
#ifdef ALPHA_SATURN_D3D11
    std::shared_ptr<GpuJob> gpuJob();
    std::uint64_t pendingGpuField();
    void waitGpuWake(std::chrono::milliseconds);
    void completeGpu(const std::shared_ptr<GpuJob>&,std::string error={});
#endif
};
}
