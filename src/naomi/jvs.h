// Native NAOMI MIE/JVS packet adapter, single direct request/reply pass.
// Protocol adapted from Flycast 5aa091fde632fb332c8d8c34e280d62dc951954c
// core/hw/maple/maple_jvs.cpp, Copyright 2020 flyinghead, GPL-2.0-or-later.
// Profile: one SEGA 837-13551 board (two players); no device CPU interpreter.
#pragma once
#include <algorithm>
#include <array>
#include <cstring>
#include <functional>
#include <span>
#include <stdexcept>
#include <vector>
#include "dream/runtime/maple/maple.h"

namespace alpha::naomi {
class Jvs final : public dream::maple::Device {
    using Bytes=std::vector<std::uint8_t>;
    using View=std::span<const std::uint8_t>;
public:
    // JVS active-high bits: start15, service14, up13/down12/left11/right10,
    // six attacks9..4, test18, coin19. Host mapping is outside the protocol.
    std::array<std::uint32_t,2> inputs{};
    std::array<std::uint8_t,128> eeprom{};
    std::function<void()> on_eeprom_write;
    std::uint64_t requests=0,digital_reads=0,eeprom_writes=0;
    bool vmu_enabled=false;
    static std::array<std::uint8_t,2> game_crc(const std::uint8_t* bytes){
        std::uint32_t crc=0xdebdeb00u;for(unsigned i=0;i<24;++i){crc=(crc&0xffffff00u)|bytes[i];for(unsigned b=0;b<8;++b)crc=(crc<<1)+((crc&0x80000000u)?0x10210000u:0);}
        for(unsigned b=0;b<8;++b)crc=(crc<<1)+((crc&0x80000000u)?0x10210000u:0);return {std::uint8_t(crc>>16),std::uint8_t(crc>>24)};
    }
    void enforce_vmu_mode(){
        if(!vmu_enabled)return;
        // Original configuration loader 8C02419C copies payload byte12 into
        // 8C4468FC. Value1 selects the SEGA VM kit (B1/C1); value0 disables it.
        for(unsigned record=0;record<2;++record){auto* header=eeprom.data()+36+record*4;auto* data=eeprom.data()+44+record*24;auto crc=game_crc(data);
            if(header[2]!=24||header[3]!=24||header[0]!=crc[0]||header[1]!=crc[1]||std::memcmp(data,"0YCB",4))continue;
            data[12]=1;crc=game_crc(data);header[0]=crc[0];header[1]=crc[1];
        }
    }
    // Fixed product policy, not a user setting. NAOMI coin preset 27 (stored
    // as 26) is Free Play; preserve both records and their independent CRCs.
    void enforce_free_play() {
        for(unsigned base:{0u,18u}) {
            eeprom[base+9]=26;
            std::uint32_t crc=0xdebdeb00u;
            for(unsigned i=2;i<18;++i) {
                crc=(crc&0xffffff00u)|eeprom[base+i];
                for(unsigned bit=0;bit<8;++bit)crc=(crc<<1)+((crc&0x80000000u)?0x10210000u:0);
            }
            for(unsigned bit=0;bit<8;++bit)crc=(crc<<1)+((crc&0x80000000u)?0x10210000u:0);
            eeprom[base]=crc>>16;eeprom[base+1]=crc>>24;
        }
        enforce_vmu_mode();
    }
    std::uint32_t functions() const noexcept override {return 0;}
    dream::maple::Reply handle(std::uint8_t,const std::uint32_t*,std::size_t,
                              dream::maple::Payload&) override {
        throw std::runtime_error("NAOMI MIE requires complete Maple frames");
    }
    bool raw_handle(std::uint32_t header,const std::uint32_t* args,std::size_t count,
                    std::vector<std::uint32_t>& out) override {
        View in(reinterpret_cast<const std::uint8_t*>(args),count*4);
        Bytes bytes;const auto command=header&255;++requests;
        auto normal=[&](unsigned code,View payload={}) {
            bytes.push_back(code);bytes.push_back(header>>16);bytes.push_back(header>>8);
            bytes.push_back(payload.size()/4);append(bytes,payload);
        };
        switch(command) {
        case 1:normal(5);break;
        case 2:normal(6);break;
        case 3:case 4:normal(7);break;
        case 0x84:normal(0x85,std::array<std::uint8_t,4>{});break;
        case 0x82: {
            constexpr char id[56]="315-6149    COPYRIGHT SEGA ENTERPRISES CO,LTD.  1998";
            reply(bytes,0x83,7);append(bytes,{reinterpret_cast<const std::uint8_t*>(id),28});
            reply(bytes,0x83,5);append(bytes,{reinterpret_cast<const std::uint8_t*>(id+28),20});break;
        }
        case 0x80: {
            require(in,0,4);
            if(in[1]==0xff) {for(auto& r:repeat_)r.clear();reply(bytes,7);break;}
            const unsigned size=in[0]==0xff?28:24;
            require(in,0,28);require(in,4,size);
            const unsigned address=(unsigned(in[2])<<8)|in[3];
            if(address+size>65536)throw std::runtime_error("MIE firmware upload outside RAM");
            // The board protocol is implemented natively; validate and checksum
            // uploads without executing the peripheral's uploaded firmware.
            std::uint8_t sum=0;for(unsigned i=0;i<28;++i)sum+=in[i];
            reply(bytes,0x80,1);word(bytes,sum);reply(bytes,7);break;
        }
        case 0x86:bridge(in,bytes);break;
        default:reply(bytes,0xfd);break;
        }
        if(bytes.size()%4)throw std::runtime_error("MIE reply is not word aligned");
        out.resize(bytes.size()/4);
        if(!bytes.empty())std::memcpy(out.data(),bytes.data(),bytes.size());
        return true;
    }
private:
    std::array<Bytes,32> repeat_,receive_;
    std::array<unsigned,2> coins_{};
    std::array<bool,2> old_coin_{};
    static void require(View v,std::size_t pos,std::size_t size) {
        if(pos>v.size()||size>v.size()-pos)throw std::runtime_error("truncated native JVS packet");
    }
    static void append(Bytes& out,View in) {out.insert(out.end(),in.begin(),in.end());}
    static void word(Bytes& out,std::uint32_t v) {
        for(unsigned i=0;i<4;++i)out.push_back(v>>(8*i));
    }
    static void reply(Bytes& out,unsigned code,unsigned words=0) {
        out.insert(out.end(),{static_cast<std::uint8_t>(code),0,0x20,static_cast<std::uint8_t>(words)});
    }
    static std::uint8_t sense(unsigned node) {return node==1?0x8e:0x8f;}
    Bytes board(View in) {
        require(in,0,1);
        if(in[0]==0xf0)return {};
        if(in[0]==0xf1&&(in.size()<2||in[1]!=1))return {};
        Bytes out{0xe0,0,0,1};
        switch(in[0]) {
        case 0xf1:out.insert(out.end(),{1,5});break;
        case 0x10: {
            constexpr char id[]="SEGA ENTERPRISES,LTD.;I/O BD JVS;837-13551 ;Ver1.00;98/10";
            out.push_back(1);append(out,{reinterpret_cast<const std::uint8_t*>(id),sizeof id});break;
        }
        case 0x11:out.insert(out.end(),{1,0x11});break;
        case 0x12:out.insert(out.end(),{1,0x20});break;
        case 0x13:out.insert(out.end(),{1,0x10});break;
        case 0x14:out.insert(out.end(),{1,1,2,13,0,2,2,0,0,3,8,16,0,0x12,6,0,0,0});break;
        case 0x15:out.push_back(1);break;
        default:
            if(in[0]<0x20||in[0]>0x38) {out[3]=2;break;}
            for(unsigned pos=0;pos<in.size();) {
                const auto op=in[pos];
                if(op==0x20) {
                    require(in,pos,3);const unsigned players=in[pos+1],width=in[pos+2];
                    if(players>2||width<1||width>2)throw std::runtime_error("unsupported JVS input geometry");
                    out.push_back(1);out.push_back((inputs[0]&(1u<<18))?0x80:0);
                    for(unsigned p=0;p<players;++p) {
                        auto v=inputs[p];
                        if((v&0x3000)==0x3000)v&=~0x3000u;
                        if((v&0xc00)==0xc00)v&=~0xc00u;
                        out.push_back(v>>8);if(width==2)out.push_back(v);
                    }
                    ++digital_reads;pos+=3;
                } else if(op==0x21) {
                    require(in,pos,2);const auto n=in[pos+1];
                    if(n>2)throw std::runtime_error("unsupported JVS coin slot");
                    out.push_back(1);
                    for(unsigned p=0;p<n;++p) {
                        const bool held=(inputs[p]&(1u<<19))!=0;
                        if(held&&!old_coin_[p])++coins_[p];old_coin_[p]=held;
                        out.push_back((coins_[p]>>8)&0x3f);out.push_back(coins_[p]);
                    }
                    pos+=2;
                } else if(op==0x22) {
                    require(in,pos,2);if(in[pos+1]>8)throw std::runtime_error("unsupported JVS analog channel");
                    out.push_back(1);for(unsigned i=0;i<in[pos+1];++i)out.insert(out.end(),{0x80,0});pos+=2;
                } else if(op==0x32||op==0x33) {
                    require(in,pos,2);require(in,pos+2,in[pos+1]);out.push_back(1);pos+=in[pos+1]+2;
                } else if(op==0x30) {
                    require(in,pos,4);unsigned slot=in[pos+1];
                    if(slot>0&&slot<=2)coins_[slot-1]-=(unsigned(in[pos+2])<<8)|in[pos+3];
                    out.push_back(1);pos+=4;
                } else {out.push_back(2);break;}
            }
        }
        if(out.size()>254)throw std::runtime_error("JVS response overflow");
        out[2]=out.size()-2;std::uint8_t checksum=0;
        for(unsigned i=1;i<out.size();++i)checksum+=out[i];out.push_back(checksum);
        return out;
    }
    void send(unsigned node,unsigned channel,View command,bool use_repeat,bool first=false) {
        if(channel>=32)throw std::runtime_error("JVS channel overflow");
        if(node!=1&&node!=0xff)return;
        Bytes combined;
        if(use_repeat&&node!=0xff&&first)append(combined,repeat_[node-1]);
        append(combined,command);
        if(use_repeat&&node!=0xff&&!first)append(combined,repeat_[node-1]);
        if(combined.empty())return;
        auto data=board(combined);
        if(data.empty())return;
        auto& q=receive_[channel];
        if(q.size()+data.size()+3>258)throw std::runtime_error("JVS receive buffer overflow");
        q.insert(q.end(),{1,0,static_cast<std::uint8_t>(data.size())});append(q,data);
    }
    void receive(unsigned channel,Bytes& out) {
        if(channel>=32)throw std::runtime_error("JVS channel overflow");
        auto& q=receive_[channel];
        const unsigned words=q.empty()?5:((q.size()+22)/4+1);
        reply(out,0x87,words);const auto begin=out.size();
        out.insert(out.end(),{static_cast<std::uint8_t>(q.empty()?0x32:0x16),0xff,0xff,0xff});
        word(out,0xffffff00);word(out,0);word(out,0);
        if(!q.empty()) {out.insert(out.end(),{0,static_cast<std::uint8_t>(channel),sense(q[0])});append(out,q);}
        // The original MIE's nonempty reply counts the four-byte Maple header
        // inside this transfer length, despite reporting `words` in its header.
        // Preserve its measured wire bytes; empty replies use all five words.
        out.resize(begin+(q.empty()?words:words-1)*4,0);q.clear();
    }
    void bridge(View in,Bytes& out) {
        if(in.empty()) {reply(out,0x87);return;}
        const unsigned sub=in[0];unsigned node=0,channel=0,length=0,start=0;
        if(in.size()>=3) {
            if(sub!=0x13&&in.size()>=8) {node=in[6];length=in[7];start=8;channel=in[5]&31;}
            else {node=in[1];length=in[2];start=3;}
        }
        auto command=[&]() {require(in,start,length);return in.subspan(start,length);};
        auto ack=[&](unsigned code,unsigned sense_value) {reply(out,0x87,1);out.insert(out.end(),{
            static_cast<std::uint8_t>(code),static_cast<std::uint8_t>(channel),static_cast<std::uint8_t>(sense_value),0});};
        switch(sub) {
        case 1:reply(out,0x87,1);word(out,2);break;
        case 3: {
            require(in,0,2);const auto address=in[1]%128;
            enforce_free_play();
            reply(out,0x87,32);append(out,View(eeprom).subspan(address));break;
        }
        case 0xb: {
            require(in,0,4);const unsigned address=in[1]%128,size=std::min<unsigned>(128-address,in[2]);
            require(in,4,size);std::copy_n(in.data()+4,size,eeprom.data()+address);++eeprom_writes;
            enforce_free_play();
            if(on_eeprom_write)on_eeprom_write();reply(out,0x87,1);append(out,View(eeprom).first(4));break;
        }
        case 0x31:reply(out,0x87,5);append(out,std::array<std::uint8_t,20>{0x32,0xff,0xff,0xff,0,0xff,0xf9,0xff});break;
        case 0x13:
            if(length&&node>0&&node<=31) {auto data=command();repeat_[node-1]=Bytes(data.begin(),data.end());}
            reply(out,0x87,1);out.insert(out.end(),{0x14,0,static_cast<std::uint8_t>(length+1),0});break;
        case 0x15:require(in,0,2);receive(in[1],out);break;
        case 0x17:case 0x19:case 0x21:
            receive_[channel].clear();send(node,channel,command(),sub!=0x17,sub==0x19);
            ack(0x18,sub==0x17?0x8e:sense(node));break;
        case 0x33:
            receive(channel,out);send(node,channel,command(),true);ack(0x18,sense(node));break;
        case 0x35:case 0x27: {
            if(sub==0x35)receive(channel,out);receive_[channel].clear();require(in,0,7);
            unsigned pos=7;
            for(unsigned i=0;i<in[6];++i) {
                require(in,pos,2);node=in[pos];unsigned n=in[pos+1];require(in,pos+2,n);
                send(node,channel,in.subspan(pos+2,n),true);pos+=n+2;
            }
            ack(0x26,sense(node));break;
        }
        case 0x41:case 0x47:case 0x49:case 0x4b:case 0x4f:break; // Inactive RS422.
        case 0x4d:reply(out,0x87,1);word(out,0xff000000);break;
        default:reply(out,0xfd);break;
        }
    }
};
}
