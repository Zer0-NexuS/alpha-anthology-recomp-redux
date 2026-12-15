#include "original_app_state.h"
#include "original_save.h"
#include <sodium.h>
#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace alpha::native_options {
namespace {
constexpr size_t maximum=2*1024*1024+0x4000;
void require(bool ok){if(!ok)throw std::runtime_error("Invalid original menu application state");}
struct Buffer {
    std::vector<uint8_t> bytes;
    void put(uint64_t value,unsigned count){for(unsigned n=0;n<count;n++)bytes.push_back(value>>(n*8));}
    void data(std::span<const uint8_t> value){bytes.insert(bytes.end(),value.begin(),value.end());}
};
struct Reader {
    std::span<const uint8_t> bytes;size_t at=0;
    std::span<const uint8_t> data(size_t count){require(count<=bytes.size()-at);auto result=bytes.subspan(at,count);at+=count;return result;}
    uint64_t get(unsigned count){auto value=data(count);uint64_t result=0;for(unsigned n=0;n<count;n++)result|=uint64_t(value[n])<<(n*8);return result;}
};
void validate(const OriginalAppState& value){
    require(value.menu.size()<=2*1024*1024&&value.soundRequests.size()<=3&&value.lastP1<=0x3fff&&value.lastP2<=0x3fff);
    require(!value.exitQueued||!value.menu.empty());
    require(value.audio.remainder<59637405);
    for(auto gain:value.audio.gains)require(gain<=127);
    // The standard save codec validates the entire resident image, including
    // settings, controller assignments and display bounds.
    encodeOriginalSave(value.saveImage);
}
}
std::vector<uint8_t> encodeOriginalAppState(const OriginalAppState& value){
    validate(value);const auto saved=encodeOriginalSave(value.saveImage);Buffer payload;
    payload.put(saved.size(),4);payload.put(value.menu.size(),4);payload.data(saved);payload.data(value.menu);
    for(auto field:value.held)payload.put(field,2);for(auto field:value.repeat)payload.put(field,4);for(auto field:value.rapid)payload.put(field,1);
    payload.put(value.lastP1,8);payload.put(value.lastP2,8);payload.put(value.exitQueued,1);payload.put(value.blockActions,1);payload.put(value.recordsInstalled,1);
    payload.put(value.soundRequests.size(),1);for(const auto& request:value.soundRequests)payload.data(request);
    for(auto field:value.audio.positions)payload.put(field,4);for(auto field:value.audio.gains)payload.put(field,4);payload.put(value.audio.remainder,8);
    require(payload.bytes.size()+48<=maximum);Buffer out;out.data({reinterpret_cast<const uint8_t*>("AANAPP01"),8});out.put(1,4);out.put(payload.bytes.size(),4);
    std::array<uint8_t,32> hash{};crypto_hash_sha256(hash.data(),payload.bytes.data(),payload.bytes.size());out.data(hash);out.data(payload.bytes);return std::move(out.bytes);
}
OriginalAppState decodeOriginalAppState(std::span<const uint8_t> bytes){
    require(bytes.size()>=48&&bytes.size()<=maximum);Reader header{bytes};const auto magic=header.data(8);require(!std::memcmp(magic.data(),"AANAPP01",8));require(header.get(4)==1&&header.get(4)==bytes.size()-48);
    const auto expected=header.data(32),payload=bytes.subspan(48);std::array<uint8_t,32> hash{};crypto_hash_sha256(hash.data(),payload.data(),payload.size());require(std::equal(expected.begin(),expected.end(),hash.begin()));
    Reader reader{payload};const auto saveBytes=reader.get(4),menuBytes=reader.get(4);require(saveBytes==0x3000+80&&menuBytes<=2*1024*1024);
    OriginalAppState out;out.saveImage=decodeOriginalSave(reader.data(saveBytes));const auto menu=reader.data(menuBytes);out.menu.assign(menu.begin(),menu.end());
    for(auto& field:out.held)field=reader.get(2);for(auto& field:out.repeat)field=reader.get(4);for(auto& field:out.rapid)field=reader.get(1);
    out.lastP1=reader.get(8);out.lastP2=reader.get(8);const auto exit=reader.get(1),block=reader.get(1),records=reader.get(1);require(exit<=1&&block<=1&&records<=1);out.exitQueued=exit;out.blockActions=block;out.recordsInstalled=records;
    const auto requests=reader.get(1);require(requests<=3);out.soundRequests.resize(requests);for(auto& request:out.soundRequests){const auto data=reader.data(16);std::copy(data.begin(),data.end(),request.begin());}
    for(auto& field:out.audio.positions)field=reader.get(4);for(auto& field:out.audio.gains)field=reader.get(4);out.audio.remainder=reader.get(8);
    require(reader.at==payload.size());validate(out);return out;
}
}
