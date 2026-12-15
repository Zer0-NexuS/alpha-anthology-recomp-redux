#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>
namespace alpha::gpu {
// Raw encoded words only: no texture decoding, palette conversion or pixels.
struct WordUpload {unsigned first=0,words=0;};
struct UploadStats {std::uint64_t bytes=0;unsigned ranges=0;};
inline std::vector<WordUpload> changedWordRanges(std::span<const std::uint32_t> previous,std::span<const std::uint32_t> current){
    if(current.empty())return {};
    if(previous.size()!=current.size())return {{0,unsigned(current.size())}};
    constexpr unsigned pageWords=1024;std::vector<WordUpload> ranges;
    for(unsigned first=0;first<current.size();first+=pageWords){
        auto count=unsigned(std::min<std::size_t>(pageWords,current.size()-first));
        if(!std::memcmp(previous.data()+first,current.data()+first,count*4))continue;
        if(!ranges.empty()&&ranges.back().first+ranges.back().words==first)ranges.back().words+=count;
        else ranges.push_back({first,count});
    }return ranges;
}
class EncodedUploadCache {
    std::vector<std::uint32_t> shadow_;
public:
    void invalidate(){shadow_.clear();}
    template<class Upload> UploadStats update(std::span<const std::uint32_t> current,Upload&& upload){
        auto ranges=changedWordRanges(shadow_,current);UploadStats result;
        try{for(auto r:ranges){upload(r.first,r.words,current.data()+r.first);result.bytes+=std::uint64_t(r.words)*4;++result.ranges;}}
        catch(...){invalidate();throw;}
        if(shadow_.size()!=current.size())shadow_.assign(current.begin(),current.end());
        else for(auto r:ranges)std::memcpy(shadow_.data()+r.first,current.data()+r.first,r.words*4);
        return result;
    }
};
}
