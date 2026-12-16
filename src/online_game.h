#pragma once
#include "native_game.h"
#include "scene_composition.h"
#include "online_build_id.h"
#include "anthology_timing.h"
#include <sodium.h>
#include <algorithm>

namespace alpha {
struct OnlineRules {
    GameOptions game;
    GoldOptions gold;
    bool wide=false;
    std::string encode()const{return std::string("AARULES1\n")+game.encode()+gold.encode()+(wide?"16:9\n":"4:3\n");}
};
// Guest state contains every deterministic device and soundtrack cursor. Raster
// observers are rebuilt for each step; they never carry a socket or host clock.
class OnlineGame final:public rhk::net::Game {
    NativeGame game_;
    WideScene scene_;
    OnlineRules rules_;
    bool pictureReady_=false;
public:
    OnlineGame(std::shared_ptr<const Assets> assets,OnlineRules rules):game_(std::move(assets)),rules_(rules){}
    void reset(std::uint64_t seed)override{
        game_.reset(seed);game_.options(rules_.game);
        if(game_.data().gold)game_.goldOptions(rules_.gold);
        game_.wideGameplay(rules_.wide);
        pictureReady_=false;
    }
    rhk::net::Bytes save()const override{return game_.save();}
    void load(std::span<const std::uint8_t> bytes)override{game_.load(bytes);pictureReady_=false;}
    rhk::net::Output step(rhk::net::Pads pads)override{
        auto out=scene_.step(game_,pads);pictureReady_=true;return out;
    }
    const NativeGame& native()const{return game_;}
    NativeGame& native(){return game_;}
    bool pictureReady()const{return pictureReady_;}
    bool originalIntro()const{return pictureReady_?scene_.originalIntro():UsesAuthenticIntro(game_);}
    std::vector<std::uint32_t> picture(bool original)const{
        if(game_.data().mix)return ReadMixFrame(game_);
        if(!pictureReady_)return std::vector<std::uint32_t>((original?384:wideWidth)*224,0xff000000);
        if(!original){auto p=scene_.picture().pixels;for(auto& c:p)c|=0xff000000;return p;}
        if(game_.data().hyperMax)return ReadAuthenticFrame(game_,&scene_);
        const auto& machine=game_.machine();const auto width=machine.PictureWidth();
        if(width<384)throw std::runtime_error("Invalid online native canvas");
        std::vector<std::uint32_t> p(384*224);
        for(unsigned y=0;y<224;++y)std::copy_n(machine.Picture()+y*width+(width-384)/2,384,p.begin()+y*384);
        for(auto& c:p)c|=0xff000000;return p;
    }
};
inline rhk::net::Factory onlineFactory(std::shared_ptr<const Assets> assets,OnlineRules rules){
    return [assets=std::move(assets),rules]{return std::make_unique<OnlineGame>(assets,rules);};
}
inline rhk::net::Digest onlineIdentity(const Assets& assets,const OnlineRules& rules){
    rhk::net::Identity id;id.game_id=assets.key();id.snapshot_schema=assets.mix?"ALPHAST1-v19":assets.gold?"ALPHAST1-v10":assets.alpha2?"ALPHAST1-v11":assets.zero2alpha?"ALPHAST1-v12":assets.alpha1?"ALPHAST1-v13":assets.isAlpha3()?"ALPHAST1-v14":"ALPHAST1-v6";
    id.input_schema="P1-P2-12bit-v1";id.code=onlineBuildId;id.data=assets.identity;
    const auto bytes=rules.encode();crypto_hash_sha256(id.rules.data(),reinterpret_cast<const unsigned char*>(bytes.data()),bytes.size());
    id.tick_numerator=gameRateNumerator;id.tick_denominator=gameRateDenominator;
    return rhk::net::fingerprint(id);
}
}
