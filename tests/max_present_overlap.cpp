// Real concurrent check: the window blocks in Present while its next immutable
// packet is already prepared. FIFO/read barriers retain their original order.
#include "../src/max/frame_pacing.h"
#include "../src/max/window_queue.h"
#include <atomic>
#include <condition_variable>
#include <future>
#include <iostream>
#include <thread>
static void need(bool ok,const char*error){if(!ok)throw std::runtime_error(error);}
int main()try{
 alpha::max::WindowQueue queue;std::mutex mutex;std::condition_variable_any changed;bool release=false,built=false;unsigned notices=0;std::atomic<bool> drawn=false;
 queue.setWake([&]{std::lock_guard lock(mutex);++notices;changed.notify_all();});
 std::jthread worker([&](std::stop_token token){std::unique_lock lock(mutex);if(!changed.wait(lock,token,[&]{return release;}))return;lock.unlock();
  alpha::max::DrawPacket packet;packet.target=17;queue.submit(std::move(packet));
  {std::lock_guard done(mutex);built=true;}changed.notify_all();});
 alpha::max::presentCompletedFrame(true,[&]{drawn=true;},[&]{need(drawn,"Guest released before display image completed");{std::lock_guard lock(mutex);release=true;}changed.notify_all();},[&]{std::unique_lock lock(mutex);need(changed.wait_for(lock,std::chrono::seconds(2),[&]{return built;}),"Next field cannot prepare while Present is blocked");});worker.join();
 need(queue.pending()&&notices==1,"GPU packet did not wake the window");unsigned submissions=0;
 need(queue.drain([&](const auto&p){need(p.target==17,"Packet identity/order changed");++submissions;},[](auto){return std::vector<std::uint32_t>{};})==1&&submissions==1&&!queue.pending(),"Packet drain failed");
 std::jthread reader([&]{auto result=queue.read(81);need(result==std::vector<std::uint32_t>({81,82}),"Read barrier answer changed");});
 bool readWoke=false;{std::unique_lock lock(mutex);readWoke=changed.wait_for(lock,std::chrono::seconds(2),[&]{return notices==2;});}
 queue.drain([](const auto&){throw std::runtime_error("Read barrier reordered as a draw");},[](auto target){return std::vector<std::uint32_t>{target,target+1};});reader.join();need(readWoke,"Read barrier did not wake the window");
 std::cout<<"{\"passed\":true,\"next_field_prepared_during_blocking_present\":true,\"draw_before_release\":true,\"gpu_fifo_wakes\":2,\"read_barrier_preserved\":true,\"windows_gpu_execution\":false}\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
