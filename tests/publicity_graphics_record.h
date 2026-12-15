// Private graphics-only records. Never linked into a Windows player.
#pragma once
#include "../third_party/publicity-cps2recomp/runtime/state.h"
#include "../third_party/publicity-cps2recomp/video/native.h"
#include <filesystem>
#include <fstream>
namespace alpha::publicity::review {
inline void record(const std::filesystem::path& path,const cps2recomp::NativeVideo::FrameData& frame,const int (&inputs)[4]){
    std::vector<uint8_t> bytes;cps2recomp::Archive ar(bytes,true);
    uint64_t magic=0x3146524743504141ull;ar.Pod(magic);
    ar.Bytes(const_cast<int*>(inputs),sizeof(inputs));
    auto options=frame.options;ar.Pod(options.side);ar.Pod(options.scroll);
    uint8_t enable[3];std::memcpy(enable,frame.raster->Enable(),3);ar.Pod(enable);
    auto raster=*frame.raster;raster.Serialize(ar);
    ar.Bytes(const_cast<uint8_t*>(frame.video),0x30000);
    ar.Bytes(const_cast<cps2recomp::native_video::Layers*>(frame.layers),224*sizeof(*frame.layers));
    auto events=*frame.events;auto uploads=*frame.uploads;ar.Vec(events);ar.Vec(uploads);
    for(int n=0;n<224;++n){auto overrides=frame.overrides?frame.overrides[n]:std::vector<cps2recomp::native_video::TileOverride>{};ar.Vec(overrides);}
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path,std::ios::binary);out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
    if(!out)throw std::runtime_error("Private CP graphics record write failed");
    // Backward-compatible companion for viewport policies outside machine RAM.
    // The original record remains graphics-only, with no CPU resume state.
    const uint32_t policy=(options.outboardMeters?1u:0u)|(options.expandIntroEdges?2u:0u)|(options.solidIntroEdges?4u:0u)|(options.fillIntroLeft?8u:0u);
    std::ofstream policies(path.string()+".options",std::ios::binary);policies.write(reinterpret_cast<const char*>(&policy),sizeof(policy));
    if(!policies)throw std::runtime_error("Private CP viewport policy write failed");
}
}
