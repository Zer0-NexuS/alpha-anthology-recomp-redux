// Exercise the real worker queue; this deliberately does not emulate a GPU.
#include "session.h"
#include "command_preparation.h"
#include <cstdio>
#include <stdexcept>
#include <chrono>
#include <thread>
int main(int argc,char **argv){
 if(argc!=3&&argc!=4)return 2;try{alpha::saturn::SessionConfig config;config.disc=argv[1];config.save=argv[2];config.paced=argc==4;config.stopCycles=600ull*478660-70980;alpha::saturn::CommandPreparation preparation;alpha::saturn::Session session(config);unsigned jobs=0,frames=0;bool resized=false,overlap=false;std::thread::id helper[2];auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(45);
 for(;;){if(std::chrono::steady_clock::now()>deadline)throw std::runtime_error("GPU queue did not complete");auto job=session.gpuJob();if(job){if(job->frame.readback)throw std::runtime_error("This test cannot supply actual GPU readback");if(job->frame.present)++frames;++jobs;
   for(const auto& batch:job->frame.batches){if(batch.kind!=alpha::saturn::GpuBatch::Kind::Draw)continue;auto source=preparation.start(0,batch.source),native=preparation.start(1,batch.native);auto a=source.get(),b=native.get();helper[0]=a.worker;helper[1]=b.worker;if(a.ops.size()!=batch.source.size()||b.ops.size()!=batch.native.size())throw std::runtime_error("Parallel preparation lost commands");}
   if(frames==100&&!overlap){auto limit=std::chrono::steady_clock::now()+std::chrono::seconds(2);while(session.pendingGpuField()<=job->frame.field&&std::chrono::steady_clock::now()<limit)std::this_thread::yield();overlap=session.pendingGpuField()>job->frame.field;if(!overlap)throw std::runtime_error("Guest did not prepare its next field while the current GPU job was active");}
   session.completeGpu(job);}
  auto s=session.snapshot();if(!s.error.empty())throw std::runtime_error(s.error);if(s.generation>50&&!resized){session.screen(384);resized=true;}if(s.done){if(!frames||!resized||s.width!=384||!s.pixels.empty())throw std::runtime_error("GPU session did not retain its immutable-frame contract");break;}session.waitGpuWake(std::chrono::milliseconds(1));}
 auto main=std::this_thread::get_id(),game=session.executionThreadId();if(!overlap||helper[0]==helper[1]||helper[0]==main||helper[1]==main||game==main||helper[0]==game||helper[1]==game)throw std::runtime_error("Four independent application thread roles were not exercised");
 std::printf("{\"passed\":true,\"jobs\":%u,\"presentations\":%u,\"application_thread_roles\":4,\"guest_gpu_job_overlap\":true,\"parallel_command_preparation\":true,\"worker_queue_order\":true,\"width_change\":true,\"shutdown\":true,\"cpu_rgba_frames\":false,\"gpu_execution_tested\":false}\n",jobs,frames);return 0;
 }catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
}
