#include "game_records.h"
#include <sodium.h>
#include <cstring>
#include <stdexcept>

namespace alpha {
namespace {
void put32(uint8_t *p,uint32_t n){for(unsigned i=0;i<4;++i)p[i]=n>>(8*i);}
uint32_t get32(const uint8_t *p){return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;}
}
GameRecords GameRecords::capture(const cps2recomp::Machine &m,bool upper,bool gold,bool alpha1,bool gemfighter){
    if(unsigned(upper)+unsigned(gold)+unsigned(alpha1)+unsigned(gemfighter)>1)throw std::runtime_error("Conflicting game-record profiles");
    GameRecords out;out.upper=upper;out.gold=gold;out.alpha1=alpha1;out.gemfighter=gemfighter;out.bytes.resize(byteCount(upper,gold,alpha1,gemfighter));
    if(gemfighter){
        // Original e53641FA10..41FAA4 exports two80-byte groups, skipping
        // the16-byte transient slot after each group.
        for(unsigned group=0;group<2;++group)for(unsigned i=0;i<80;++i)
            out.bytes[group*80+i]=m.ram[0xf23c+group*96+(i^1)];
        return out;
    }
    if(alpha1){
        // Original e2063D9130..3D91BC: two contiguous80-byte groups.
        for(unsigned i=0;i<160;++i)out.bytes[i]=m.ram[0xaea0+(i^1)];
        return out;
    }
    if(gold){
        // Original Gold exporter 4B9AC0..4B9BC0: two 80-byte groups,
        // one 64-byte group, and the low byte of the word at A5+60E0.
        unsigned dst=0;
        for(auto [at,n]:{std::pair{0xDF60u,80u},std::pair{0xDFC0u,80u},std::pair{0xE020u,64u}})
            for(unsigned i=0;i<n;++i)out.bytes[dst++]=m.ram[at+(i^1)];
        out.bytes[224]=m.ram[0xE0E1];return out;
    }
    // Work RAM is stored in 68K bus byte order; do not call mutable bus reads
    // from a const capture or accidentally trigger I/O.
    for(unsigned i=0;i<out.bytes.size();++i)out.bytes[i]=m.ram[(address-0xFF0000)+(i^1)];
    for(unsigned row=0;row<out.rows();++row){out.bytes[row*stride+12]=0;out.bytes[row*stride+15]=row/(upper?35:29);}
    return out;
}
bool GameRecords::valid()const{
    if(unsigned(upper)+unsigned(gold)+unsigned(alpha1)+unsigned(gemfighter)>1||bytes.size()!=byteCount(upper,gold,alpha1,gemfighter))return false;
    if(gold||alpha1||gemfighter)return true;
    for(unsigned row=0;row<rows();++row)if(bytes[row*stride+12]||bytes[row*stride+15]!=row/(upper?35:29))return false;
    return true;
}
void GameRecords::restore(cps2recomp::Machine &m)const{
    if(!valid())throw std::runtime_error("Invalid game records");
    if(gemfighter){
        // Original e53641F7F8..41F8D4 also clears both transient slots.
        for(unsigned group=0;group<2;++group){
            for(unsigned i=0;i<80;++i)m.Write8(0xfff23c+group*96+(i^1),bytes[group*80+i]);
            for(unsigned i=0;i<16;++i)m.Write8(0xfff28c+group*96+i,0);
        }
        return;
    }
    if(alpha1){
        for(unsigned i=0;i<bytes.size();++i)m.Write8(0xffaea0+(i^1),bytes[i]);
        return;
    }
    if(gold){
        unsigned src=0;
        for(auto [at,n]:{std::pair{0xFFDF60u,80u},std::pair{0xFFDFC0u,80u},std::pair{0xFFE020u,64u}})
            for(unsigned i=0;i<n;++i)m.Write8(at+(i^1),bytes[src++]);
        // The original importer clears the two 16-byte transient slots.
        for(auto at:{0xFFDFB0u,0xFFE010u})for(unsigned i=0;i<16;++i)m.Write8(at+i,0);
        m.Write16(0xFFE0E0,bytes[224]);return;
    }
    const bool clearMarks=m.Read8(0xFF80E8)!=0; // original host A5+$E9
    for(unsigned row=0;row<rows();++row){
        const uint32_t at=address+row*stride;
        const uint8_t mark=clearMarks?0:m.Read8(at+(12^1));
        for(unsigned col=0;col<stride;++col)m.Write8(at+(col^1),bytes[row*stride+col]);
        m.Write8(at+(12^1),mark);
    }
}
std::vector<uint8_t> GameRecords::encode(const std::array<uint8_t,32> &identity)const{
    if(!valid())throw std::runtime_error("Invalid game records");
    std::vector<uint8_t> out(80+bytes.size());std::memcpy(out.data(),"ALPHAREC",8);put32(out.data()+8,1);put32(out.data()+12,bytes.size());
    std::copy(identity.begin(),identity.end(),out.begin()+16);std::copy(bytes.begin(),bytes.end(),out.begin()+80);
    crypto_hash_sha256(out.data()+48,bytes.data(),bytes.size());return out;
}
GameRecords GameRecords::decode(std::span<const uint8_t> in,const std::array<uint8_t,32> &identity,bool upper,bool gold,bool alpha1,bool gemfighter){
    const unsigned length=byteCount(upper,gold,alpha1,gemfighter);
    if(in.size()!=80+length||std::memcmp(in.data(),"ALPHAREC",8)||get32(in.data()+8)!=1||get32(in.data()+12)!=length||
       !std::equal(identity.begin(),identity.end(),in.begin()+16))throw std::runtime_error("Incompatible game-record file");
    std::array<uint8_t,32> hash{};crypto_hash_sha256(hash.data(),in.data()+80,length);
    if(!std::equal(hash.begin(),hash.end(),in.begin()+48))throw std::runtime_error("Corrupt game-record file");
    GameRecords out;out.upper=upper;out.gold=gold;out.alpha1=alpha1;out.gemfighter=gemfighter;out.bytes.resize(length);std::copy(in.begin()+80,in.end(),out.bytes.begin());
    if(!out.valid())throw std::runtime_error("Invalid game-record layout");return out;
}
}
