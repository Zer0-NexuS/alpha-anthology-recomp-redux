#pragma once
#include <sodium.h>
#include <algorithm>
#include <cstring>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>
#include "video_geometry.h"
#include "../third_party/cps2recomp/video/video.h"

namespace alpha {
// File-only presentation envelope. Deterministic game/rollback snapshots keep
// their existing format and never include renderer output or host preferences.
struct StateWithFrame {
    std::vector<uint8_t> state;
    std::vector<uint32_t> frame;
    std::vector<uint32_t> wideFrame;
    std::vector<uint8_t> nativeState;
};
inline constexpr size_t stateFileLimit=9*1024*1024;
inline constexpr size_t mixPicturePixels=cps2recomp::Video::kTurboWidth*cps2recomp::Video::kTurboHeight;
inline std::vector<uint8_t> EncodeStateWithFrame(std::span<const uint8_t> state,std::span<const uint32_t> frame,std::span<const uint32_t> wideFrame={},std::span<const uint8_t> nativeState={}){
    const bool mix=frame.size()==mixPicturePixels&&wideFrame.empty()&&nativeState.empty();
    if(state.size()<80||state.size()>8*1024*1024+80||(!mix&&frame.size()!=sourcePixels)||(!wideFrame.empty()&&wideFrame.size()!=widePixels&&wideFrame.size()!=480*270))
        throw std::runtime_error("Invalid save presentation dimensions");
    if(!nativeState.empty()&&(wideFrame.size()!=widePixels||nativeState.size()>2*1024*1024+0x4000))
        throw std::runtime_error("Invalid native menu file state");
    // UI3 keeps both views. Loading while paused can switch display modes
    // without advancing the game or attempting to recreate lost raster state.
    const size_t pixels=frame.size()+wideFrame.size();
    const size_t header=nativeState.empty()?48:52;
    std::vector<uint8_t> out(header+state.size()+pixels*4+nativeState.size());
    if(out.size()>stateFileLimit)throw std::runtime_error("Save presentation exceeds file limit");
    std::memcpy(out.data(),mix?"ALPHAUI5":!nativeState.empty()?"ALPHAUI4":wideFrame.empty()?"ALPHAUI1":wideFrame.size()==widePixels?"ALPHAUI3":"ALPHAUI2",8);
    auto put=[](uint8_t* p,uint32_t n){for(unsigned i=0;i<4;++i)p[i]=n>>(i*8);};
    put(out.data()+8,state.size());put(out.data()+12,pixels);
    if(!nativeState.empty())put(out.data()+48,nativeState.size());
    std::copy(state.begin(),state.end(),out.begin()+header);
    for(size_t i=0;i<frame.size();++i)put(out.data()+header+state.size()+i*4,frame[i]);
    for(size_t i=0;i<wideFrame.size();++i)put(out.data()+header+state.size()+(frame.size()+i)*4,wideFrame[i]);
    std::copy(nativeState.begin(),nativeState.end(),out.begin()+header+state.size()+pixels*4);
    crypto_hash_sha256(out.data()+16,out.data()+48,out.size()-48);return out;
}
inline StateWithFrame DecodeStateWithFrame(std::span<const uint8_t> data){
    // Earlier builds wrote the deterministic snapshot directly. Keep them
    // readable; they simply have no stored paused-picture presentation.
    if(data.size()>=80&&data.size()<=8*1024*1024+80&&!std::memcmp(data.data(),"ALPHAST1",8))
        return {{data.begin(),data.end()},{}};
    if(data.size()<48||data.size()>stateFileLimit)
        throw std::runtime_error("Invalid save presentation header");
    const bool native=!std::memcmp(data.data(),"ALPHAUI4",8),legacyWide=!std::memcmp(data.data(),"ALPHAUI2",8),wide=native||!std::memcmp(data.data(),"ALPHAUI3",8);
    const bool mix=!std::memcmp(data.data(),"ALPHAUI5",8);
    if(!mix&&!wide&&!legacyWide&&std::memcmp(data.data(),"ALPHAUI1",8))throw std::runtime_error("Invalid save presentation header");
    auto get=[](const uint8_t* p){return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;};
    const uint32_t bytes=get(data.data()+8),pixels=get(data.data()+12);
    if(native&&data.size()<52)throw std::runtime_error("Invalid native menu file header");
    const size_t header=native?52:48,nativeBytes=native?get(data.data()+48):0;
    const unsigned wideCount=wide?widePixels:legacyWide?480*270:0;
    const size_t frameCount=mix?mixPicturePixels:sourcePixels;
    if(bytes<80||bytes>8*1024*1024+80||pixels!=frameCount+wideCount||nativeBytes>2*1024*1024+0x4000||(native&&!nativeBytes)||data.size()!=header+size_t(bytes)+size_t(pixels)*4+nativeBytes)
        throw std::runtime_error("Invalid save presentation size");
    uint8_t hash[32];crypto_hash_sha256(hash,data.data()+48,data.size()-48);
    if(std::memcmp(hash,data.data()+16,32))throw std::runtime_error("Corrupt save presentation");
    StateWithFrame out{{data.begin()+header,data.begin()+header+bytes},std::vector<uint32_t>(frameCount),std::vector<uint32_t>(wideCount)};
    for(size_t i=0;i<out.frame.size();++i)out.frame[i]=get(data.data()+header+bytes+i*4);
    for(size_t i=0;i<out.wideFrame.size();++i)out.wideFrame[i]=get(data.data()+header+bytes+(out.frame.size()+i)*4);
    out.nativeState.assign(data.end()-nativeBytes,data.end());
    return out;
}
}
