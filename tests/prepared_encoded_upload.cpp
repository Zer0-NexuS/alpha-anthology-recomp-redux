#include "../src/gpu/prepared_encoded_upload.h"
#include <iostream>
#include <random>
#include <thread>
#include <future>
using namespace alpha::gpu;
static unsigned checks=0;
static void check(bool v){++checks;if(!v)throw std::runtime_error("Prepared resource reconstruction failed");}
int main()try{
    EncodedResourcePlanner planner;PreparedUploadState consumer;
    std::vector<std::uint8_t> source(16*1024*1024),destination(source.size(),0xee);
    auto upload=[&](unsigned first,unsigned words,const void* p){std::memcpy(destination.data()+first*4,p,words*4);};
    std::mt19937 random(0x3141);
    for(unsigned frame=0;frame<180;++frame){
        // Vary raw texture/palette words plus the game-visible framebuffer;
        // include adjacent pages, disjoint pages, every boundary and no change.
        if(frame%7)for(unsigned i=0;i<(frame%11)*71;++i)source[random()%source.size()]=std::uint8_t(random());
        if(frame%3){source.front()^=1;source.back()^=2;source[4095]^=4;source[4096]^=8;}
        auto plan=planner.prepare(source);check(plan.bytes.data()==source.data());
        auto stats=consumer.update(plan,upload);check(destination==source);check(stats.bytes<=source.size());
        if(frame==0)check(stats.bytes==source.size());
        if(frame==70){consumer.invalidate();std::fill(destination.begin(),destination.end(),0xaa);}
        if(frame==90){auto skipped=planner.prepare(source);source[123]^=0xff;}
    }
    auto unchanged=planner.prepare(source);check(consumer.update(unchanged,upload).bytes==0);
    source.resize(8*1024*1024);destination.resize(source.size());auto resized=planner.prepare(source);
    check(consumer.update(resized,upload).bytes==source.size());check(destination==source);
    EncodedResourcePlanner restarted;auto next=restarted.prepare(source);
    check(consumer.update(next,upload).bytes==source.size());
    source[0]^=0xff;auto failing=restarted.prepare(source);bool caught=false;
    try{consumer.update(failing,[&](auto,auto,const void*){throw std::runtime_error("Device failure");});}catch(...){caught=true;}
    check(caught);next=restarted.prepare(source);check(consumer.update(next,upload).bytes==source.size());check(destination==source);
    next.ranges={{unsigned(source.size()/4),1}};caught=false;try{consumer.update(next,upload);}catch(...){caught=true;}check(caught);
    // The producer waits until the consumer has copied the lease, including
    // cross-thread queue movement, before changing its memory for the next frame.
    std::promise<PreparedEncodedUpload> send;std::promise<void> consumed;
    auto complete=consumed.get_future();auto incoming=send.get_future();
    std::thread producer([&]{send.set_value(restarted.prepare(source));complete.get();source[42]^=0x80;});
    auto leased=incoming.get();check(leased.bytes[42]==source[42]);consumer.update(leased,upload);check(destination==source);
    consumed.set_value();producer.join();check(destination[42]!=source[42]);
    std::cout<<"{\"passed\":true,\"checks\":"<<checks<<",\"raw_memory_only\":true,\"windows_gpu_execution\":false}\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
