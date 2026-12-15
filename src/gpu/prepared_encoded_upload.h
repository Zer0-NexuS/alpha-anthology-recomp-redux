#pragma once
#include "encoded_upload.h"
#include <atomic>
#include <limits>
#include <stdexcept>

namespace alpha::gpu {
// A read-only lease on encoded game memory, valid until the synchronous render
// callback returns. The game worker cannot resume or apply framebuffer feedback
// during that callback. This contains no decoded textures or host pixels.
struct PreparedEncodedUpload {
    std::span<const std::uint8_t> bytes;
    std::vector<WordUpload> ranges;
    std::uint64_t stream=0,revision=0;
    explicit operator bool()const{return stream!=0;}
};
class EncodedResourcePlanner {
    inline static std::atomic<std::uint64_t> nextStream_{1};
    const std::uint64_t stream_=nextStream_.fetch_add(1,std::memory_order_relaxed);
    std::uint64_t revision_=0;
    std::vector<std::uint8_t> previous_;
public:
    EncodedResourcePlanner()=default;
    EncodedResourcePlanner(const EncodedResourcePlanner&)=delete;
    PreparedEncodedUpload prepare(std::span<const std::uint8_t> current){
        if(current.empty()||current.size()%4||current.size()/4>std::numeric_limits<unsigned>::max())
            throw std::runtime_error("Invalid encoded video memory");
        PreparedEncodedUpload result;result.bytes=current;result.stream=stream_;result.revision=++revision_;
        if(previous_.size()!=current.size()){
            result.ranges.push_back({0,unsigned(current.size()/4)});
            previous_.assign(current.begin(),current.end());
        }else{
            constexpr std::size_t pageBytes=4096;
            for(std::size_t first=0;first<current.size();first+=pageBytes){
                const auto count=std::min(pageBytes,current.size()-first);
                if(!std::memcmp(previous_.data()+first,current.data()+first,count))continue;
                const auto word=unsigned(first/4),words=unsigned(count/4);
                if(!result.ranges.empty()&&result.ranges.back().first+result.ranges.back().words==word)
                    result.ranges.back().words+=words;
                else result.ranges.push_back({word,words});
                std::memcpy(previous_.data()+first,current.data()+first,count);
            }
        }
        return result;
    }
};
// Consumer state is separate from planning. A reset, missed packet or new game
// session forces a complete upload before incremental updates can resume.
class PreparedUploadState {
    std::uint64_t stream_=0,revision_=0;
    std::size_t bytes_=0;
public:
    void invalidate(){stream_=revision_=bytes_=0;}
    template<class Upload> UploadStats update(const PreparedEncodedUpload& plan,Upload&& upload){
        if(!plan||!plan.revision||plan.bytes.empty()||plan.bytes.size()%4||plan.bytes.size()/4>std::numeric_limits<unsigned>::max())
            throw std::runtime_error("Invalid prepared video upload");
        const auto words=unsigned(plan.bytes.size()/4);unsigned end=0;
        for(auto range:plan.ranges){
            if(!range.words||range.first<end||range.first>words||range.words>words-range.first)
                throw std::runtime_error("Invalid prepared video upload range");
            end=range.first+range.words;
        }
        UploadStats result;
        auto apply=[&](WordUpload range){upload(range.first,range.words,plan.bytes.data()+std::size_t(range.first)*4);result.bytes+=std::uint64_t(range.words)*4;++result.ranges;};
        try{
            if(stream_!=plan.stream||revision_+1!=plan.revision||bytes_!=plan.bytes.size())apply({0,words});
            else for(auto range:plan.ranges)apply(range);
        }catch(...){invalidate();throw;}
        stream_=plan.stream;revision_=plan.revision;bytes_=plan.bytes.size();return result;
    }
};
}
