#include "../src/state_with_frame.h"
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>

int main(int argc,char** argv)try{
    if(argc<2||argc>3)throw std::runtime_error("usage: state_with_frame original-legacy-state [native-application-state]");
    std::ifstream file(argv[1],std::ios::binary);if(!file)throw std::runtime_error("Missing original save fixture");
    std::vector<uint8_t> state((std::istreambuf_iterator<char>(file)),{});
    auto legacy=alpha::DecodeStateWithFrame(state);
    if(legacy.state!=state||!legacy.frame.empty())throw std::runtime_error("Legacy file bytes changed");
    std::vector<uint32_t> frame(384*224);
    for(unsigned y=0;y<224;++y)for(unsigned x=0;x<384;++x)frame[y*384+x]=0xFF000000u|((x%256)<<16)|((y%256)<<8)|((x+y)%256);
    frame[0]=0xFF102030;
    auto saved=alpha::EncodeStateWithFrame(state,frame);
    const auto first=48+state.size();
    if(!std::equal(saved.begin()+first,saved.begin()+first+4,std::array<uint8_t,4>{0x30,0x20,0x10,0xFF}.begin()))throw std::runtime_error("Picture byte order differs");
    auto cold=alpha::DecodeStateWithFrame(saved);
    if(cold.state!=state||cold.frame!=frame)throw std::runtime_error("State/picture cold decode differs");
    std::vector<uint32_t> wide(alpha::widePixels);
    for(unsigned y=0;y<alpha::wideHeight;++y)for(unsigned x=0;x<alpha::wideWidth;++x)wide[y*alpha::wideWidth+x]=0xFF000000u|((y%256)<<16)|((x%256)<<8)|((x+y)%256);
    auto both=alpha::EncodeStateWithFrame(state,frame,wide);
    auto restored=alpha::DecodeStateWithFrame(both);
    if(restored.state!=state||restored.frame!=frame||restored.wideFrame!=wide||!cold.wideFrame.empty())throw std::runtime_error("Original/wide presentation migration differs");
    auto oldWide=alpha::EncodeStateWithFrame(state,frame,std::vector<uint32_t>(480*270,0xFF102030));
    auto oldDecoded=alpha::DecodeStateWithFrame(oldWide);
    if(oldDecoded.state!=state||oldDecoded.frame!=frame||oldDecoded.wideFrame.size()!=480*270)throw std::runtime_error("Legacy UI2 file migration differs");
    unsigned rejected=0;
    for(unsigned n=0;n<6;++n){auto bad=saved;if(n==0)bad.resize(47);if(n==1)bad[0]^=1;if(n==2)bad[8]^=1;if(n==3)bad[12]^=1;if(n==4)bad[48]^=1;if(n==5)bad.back()^=1;
        try{alpha::DecodeStateWithFrame(bad);}catch(const std::exception&){++rejected;}}
    if(rejected!=6)throw std::runtime_error("Malformed state/picture file accepted");
    for(unsigned n=0;n<4;++n){auto bad=both;if(n==0)bad.resize(47);if(n==1)bad[12]^=1;if(n==2)bad[48]^=1;if(n==3)bad.back()^=1;
        try{alpha::DecodeStateWithFrame(bad);}catch(const std::exception&){++rejected;}}
    if(rejected!=10)throw std::runtime_error("Malformed dual-view save accepted");
    if(argc==3){
        std::ifstream input(argv[2],std::ios::binary);if(!input)throw std::runtime_error("Missing native application fixture");
        std::vector<uint8_t> native((std::istreambuf_iterator<char>(input)),{});
        auto current=alpha::EncodeStateWithFrame(state,frame,wide,native);auto decoded=alpha::DecodeStateWithFrame(current);
        if(decoded.state!=state||decoded.frame!=frame||decoded.wideFrame!=wide||decoded.nativeState!=native)
            throw std::runtime_error("Native UI4 state/picture/application restoration differs");
        unsigned nativeRejected=0;
        for(unsigned n=0;n<6;++n){auto bad=current;
            if(n==0)bad.resize(51);if(n==1)bad[48]^=1;if(n==2)bad.back()^=1;
            if(n==3)std::fill(bad.begin()+48,bad.begin()+52,255);
            if(n==4)std::fill(bad.begin()+48,bad.begin()+52,0);
            if(n==5)bad[12]^=1;
            try{alpha::DecodeStateWithFrame(bad);}catch(const std::exception&){nativeRejected++;}
        }
        if(nativeRejected!=6)throw std::runtime_error("Malformed native UI4 envelope accepted");
        std::cout<<"Native file envelope UI4: actual application bytes and both frame views exact; 6/6 invalid envelopes rejected; UI1/UI2/UI3/raw compatibility retained.\n";
    }
    std::cout<<"Save presentation: original legacy and UI1 files retained; all 86016 original and 114688 native-wide pixels cold-restored with exact byte order; 10/10 malformed/corrupt files rejected.\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
