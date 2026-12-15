// Original compiled Secret/Extra copy oracle, startup, legacy files and states.
#include "../src/native_game.h"
#include "../cache/aot/native_options_gold/original_menu.h"
#include <sodium.h>
#include <fstream>
#include <iostream>
#include <cstring>

static void need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
static void seal(std::vector<uint8_t>& bytes,unsigned version){
    for(unsigned n=0;n<4;++n){bytes[8+n]=version>>(8*n);bytes[12+n]=unsigned(bytes.size()-80)>>(8*n);}
    crypto_hash_sha256(bytes.data()+48,bytes.data()+80,bytes.size()-80);
}
int main(int argc,char** argv)try{
    if(argc!=3||sodium_init()<0)return 2;
    auto assets=std::make_shared<alpha::Assets>(argv[1]);need(assets->gold,"Gold required");
    const std::filesystem::path out=argv[2];std::filesystem::create_directories(out);
    alpha::NativeGame game(assets);auto& machine=game.machine();
    std::vector<uint8_t> memory(32*1024*1024),scratch(0x4000),vectors;
    constexpr uint32_t saved=0x1000000,native=0x1800000;
    auto pointer=[&](uint32_t at,unsigned n)->uint8_t*{
        if(at<memory.size()&&n<=memory.size()-at)return memory.data()+at;
        if(at>=0x70000000&&at-0x70000000+n<=scratch.size())return scratch.data()+at-0x70000000;
        throw std::runtime_error("Original native Secret copy escaped its bounded memory");
    };
    alpha::native_options::Context context;
    context.read=[&](uint32_t at,unsigned n){uint64_t value=0;auto p=pointer(at,n);for(unsigned i=0;i<n;++i)value|=uint64_t(p[i])<<(8*i);return value;};
    context.write=[&](uint32_t at,uint64_t value,unsigned n){auto p=pointer(at,n);for(unsigned i=0;i<n;++i)p[i]=value>>(8*i);};
    context.store(0x19e438,saved,4);context.store(0x70001114,native,4);
    for(unsigned seed=0;seed<1024;++seed){
        alpha::GoldOptions options;
        for(unsigned i=0;i<8;++i)options.secret[i]=uint8_t(seed*53+i*37);
        options.extra={uint8_t(seed*17),uint8_t(seed&63)};options.nativeExtraTail=uint8_t(seed*29);
        std::copy(options.secret.begin(),options.secret.end(),memory.begin()+saved+0x1cbc);
        memory[saved+0x1cb6]=options.extra[0];memory[saved+0x1cb7]=options.extra[1];memory[saved+0x1cb8]=options.nativeExtraTail;
        context.pc=0x4b9768;unsigned calls=0;
        while(context.pc!=0x4b97b0){
            need(++calls<128,"Original native Secret copy did not terminate");
            if(alpha::native_options::gold::dispatch(context))continue;
            need(context.pc==0x118a60,"Original native Secret copy called an unexpected platform service");
            const auto dst=uint32_t(context.get(4)),src=uint32_t(context.get(5)),n=uint32_t(context.get(6));
            need((dst==native-0x28ce&&src==saved+0x1cbc&&n==8)
                ||(dst==native-0x28ab&&src==saved+0x1cb6&&n==3),"Original Secret copy arguments differ");
            std::memmove(pointer(dst,n),pointer(src,n),n);context.put(2,dst);context.pc=uint32_t(context.get(31));
        }
        const auto before=machine.ram;options.apply(machine);
        for(unsigned i=0;i<8;++i){const auto expected=memory[native-0x28ceu+i];need(machine.Read8((0xff5732u+i)^1u)==expected,"Gold Secret copy differs from original compiled source");vectors.push_back(expected);}
        for(unsigned i=0;i<3;++i){const auto expected=memory[native-0x28ab+i];need(machine.Read8((0xff5755u+i)^1u)==expected,"Gold Extra copy differs from original compiled source");vectors.push_back(expected);}
        for(unsigned i=0;i<before.size();++i){
            bool allowed=i==0x8099||(i>=0x5732&&i<0x573a)||i==0x5754||i==0x5756||i==0x5757;
            for(auto address:alpha::GoldOptions::addresses)allowed|=i==(address&65535);
            need(allowed||machine.ram[i]==before[i],"Secret application changed unrelated game RAM");
        }
        need(alpha::GoldOptions::decode(options.encode())==options,"Full native Gold configuration did not roundtrip");
    }
    for(const char* old:{"ALPHAGOLD1\n4 1 1 2 1 0 0 0\n","ALPHAGOLD2\n4 1 1 2 1 0 0 0 1 1\n"}){
        const auto migrated=alpha::GoldOptions::decode(old);
        need(migrated.secret==std::array<uint8_t,8>{}&&!migrated.nativeExtraTail,"Legacy Gold configuration invented Secret bits");
    }
    alpha::GoldOptions chosen;chosen.secret[0]=1;chosen.versus={1,1};game.goldOptions(chosen);game.reset(0);
    game.machine().drawing=false;for(unsigned n=0;n<120;++n)game.step({});
    need(game.recordsReady(),"Natural Gold initialization did not finish");
    for(unsigned i=0;i<8;++i)need(game.machine().Read8((0xff5732u+i)^1u)==chosen.secret[i],"Natural Gold startup lost the native Secret grid");
    const auto current=game.save();need(current[8]==10,"Gold Secret snapshot schema differs");
    alpha::NativeGame restored(assets);restored.load(current);need(restored.save()==current&&restored.goldOptions()==chosen,"Full native Gold Secret state restoration differs");
    for(auto[version,removed]:{std::pair{9u,9u},std::pair{8u,11u},std::pair{6u,19u}}){
        auto legacy=current;legacy.resize(legacy.size()-removed);seal(legacy,version);restored.load(legacy);
        need(restored.save()==current&&restored.goldOptions()==chosen,"Legacy Gold state did not recover Secret bits from its saved native RAM");
    }
    unsigned rejected=0;
    for(unsigned kind=0;kind<3;++kind){
        auto bad=current;if(kind==0){bad.pop_back();seal(bad,10);}if(kind==1)seal(bad,7);if(kind==2)bad.back()^=1;
        bool caught=false;try{restored.load(bad);}catch(const std::exception&){caught=true;}
        need(caught&&restored.save()==current,"Malformed native Secret state changed active game");rejected++;
    }
    std::ofstream f(out/"Original_Gold_Secret_Extra_Vectors.bin",std::ios::binary);f.write(reinterpret_cast<const char*>(vectors.data()),vectors.size());
    std::cout<<"GOLD_SECRET_PASS original_compiled_copy_vectors=1024 secret_bytes=8 extra_bytes=3 native_byte_lane_exact=true unrelated_RAM_unchanged=true full_config_roundtrip=true legacy_config1_2=true natural_initialization=true cold_state10=true legacy_states6_8_9=true invalid_states_transactional="<<rejected<<" original_ui_integration_pending=true\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
