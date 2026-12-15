#pragma once
#include "gpu_frame.h"
#include "core_budget.h"
#include <algorithm>
#include <array>
#include <condition_variable>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <thread>
namespace alpha::saturn {
// This is command geometry only. Texture decoding and pixel work stay on D3D.
struct PreparedCommands {
 std::vector<saturn_vk_vdp1_op> ops;
 std::array<std::uint32_t,1024> headers{};
 std::vector<std::uint32_t> references;
 std::thread::id worker;
};
inline PreparedCommands prepareCommands(std::vector<saturn_vk_vdp1_op> ops){
 if(ops.size()>16384)throw std::runtime_error("GPU command batch exceeds 16384 commands");
 PreparedCommands plan;plan.worker=std::this_thread::get_id();plan.ops=std::move(ops);std::array<std::vector<std::uint32_t>,512> bins;
 for(unsigned i=0;i<plan.ops.size();++i){const auto& op=plan.ops[i];int lo=0,hi=511,top=0,bottom=255;
  if(op.kind==SATURN_VK_VDP1_FB_WRITE){unsigned first=(op.chr&0x3ffffu)/2,last=((op.chr&0x3ffffu)+op.tw-1)/2;top=int(first/512);bottom=int(last/512);lo=top==bottom?int(first%512):0;hi=top==bottom?int(last%512):511;}
  else {lo=hi=op.xy[0];top=bottom=op.xy[1];unsigned n=op.kind==SATURN_VK_VDP1_QUAD?8:4;for(unsigned j=2;j<n;j+=2){lo=std::min(lo,op.xy[j]);hi=std::max(hi,op.xy[j]);top=std::min(top,op.xy[j+1]);bottom=std::max(bottom,op.xy[j+1]);}if(op.flip&SATURN_VDP1_DIE){top=std::min(top,top/2);bottom=std::max(bottom,bottom/2);}}
  if(hi<0||lo>511||bottom<0||top>255)continue;lo=std::clamp(lo,0,511);hi=std::clamp(hi,0,511);top=std::clamp(top,0,255);bottom=std::clamp(bottom,0,255);
  for(int y=top/16;y<=bottom/16;++y)for(int x=lo/16;x<=hi/16;++x)bins[y*32+x].push_back(i);
 }
 for(unsigned i=0;i<512;++i){plan.headers[i*2]=unsigned(plan.references.size());plan.headers[i*2+1]=unsigned(bins[i].size());plan.references.insert(plan.references.end(),bins[i].begin(),bins[i].end());}
 if(plan.references.size()>4194304u)throw std::runtime_error("GPU tile references exceed their limit");return plan;
}
class CommandPreparation {
 class Lane {
  std::mutex mutex_;std::condition_variable wake_;bool stopping_=false;
  std::optional<std::packaged_task<PreparedCommands()>> pending_;std::thread thread_;
 public:
  explicit Lane(unsigned role):thread_([this,role]{coreRole(role,role==2?"source-command-preparation":"wide-command-preparation");for(;;){std::packaged_task<PreparedCommands()> task;{std::unique_lock lock(mutex_);wake_.wait(lock,[&]{return stopping_||pending_.has_value();});if(!pending_)return;task=std::move(*pending_);pending_.reset();}wake_.notify_all();task();}}){}
  ~Lane(){{std::lock_guard lock(mutex_);stopping_=true;}wake_.notify_all();if(thread_.joinable())thread_.join();}
  std::future<PreparedCommands> start(std::vector<saturn_vk_vdp1_op> ops){
   std::packaged_task<PreparedCommands()> task([ops=std::move(ops)]()mutable{return prepareCommands(std::move(ops));});auto future=task.get_future();
   {std::unique_lock lock(mutex_);wake_.wait(lock,[&]{return !pending_;});if(stopping_)throw std::runtime_error("GPU command preparation has stopped");pending_.emplace(std::move(task));}wake_.notify_all();return future;
  }
 };
 std::array<std::unique_ptr<Lane>,2> lanes_;
public:
 CommandPreparation(){lanes_[0]=std::make_unique<Lane>(2);lanes_[1]=std::make_unique<Lane>(3);}
 std::future<PreparedCommands> start(unsigned lane,const std::vector<saturn_vk_vdp1_op>& ops){return lanes_.at(lane)->start(ops);}
};
}
