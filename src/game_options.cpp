#include "game_options.h"
#include "../third_party/cps2recomp/machine/machine.h"
#include <sstream>
#include <stdexcept>

namespace alpha {
bool Alpha2Options::valid() const {
    for(unsigned i=0;i<values.size();++i)if(values[i]>maximum[i])return false;
    return extra[1]<=0x7f&&versus[0]<=1&&versus[1]<=1;
}
void Alpha2Options::apply(cps2recomp::Machine&m)const {
    if(!valid())throw std::runtime_error("Invalid Alpha2 game options");
    // Original e543 scalar import2E2384..2E2438 and three-byte copy2E245C..2E2478.
    for(unsigned i=0;i<values.size();++i)m.Write8(GoldOptions::addresses[i],values[i]+(i==4));
    for(unsigned i=0;i<extra.size();++i)m.Write8((0xff5755u+i)^1u,extra[i]);
    for(unsigned i=0;i<secret.size();++i)m.Write8((0xff5732u+i)^1u,secret[i]);
    m.Write8(0xff8099,1);
}
void Alpha2Options::applyVersus(cps2recomp::Machine&m)const {
    if(!valid())throw std::runtime_error("Invalid Alpha2 game options");
    m.Write8(0xff56e1,versus[0]);m.Write8(0xff56e0,versus[1]);
}
std::string Alpha2Options::encode()const {
    if(!valid())throw std::runtime_error("Invalid Alpha2 game options");
    std::string s="ALPHA2RULES2\n";
    for(auto n:values)s+=std::to_string(n)+" ";for(auto n:extra)s+=std::to_string(n)+" ";for(auto n:versus)s+=std::to_string(n)+" ";
    for(auto n:secret)s+=std::to_string(n)+" ";return s+"\n";
}
Alpha2Options Alpha2Options::decode(std::string_view text){
    if(text.size()>4096)throw std::runtime_error("Alpha2 options file is too large");
    std::istringstream in{std::string(text)};std::string magic,tail;Alpha2Options out;
    if(!(in>>magic)||(magic!="ALPHA2RULES1"&&magic!="ALPHA2RULES2"))throw std::runtime_error("Invalid Alpha2 options file");
    auto read=[&](auto&list){for(auto&n:list){unsigned v;if(!(in>>v)||v>255)throw std::runtime_error("Invalid Alpha2 option value");n=v;}};
    read(out.values);read(out.extra);read(out.versus);
    if(magic=="ALPHA2RULES2")read(out.secret);
    if(in>>tail||!out.valid())throw std::runtime_error("Invalid Alpha2 option value");return out;
}
bool GoldOptions::valid() const {
    for(unsigned n=0;n<values.size();++n)if(values[n]>maximum[n])return false;
    return extra[1]<=0x3F&&versus[0]<=1&&versus[1]<=1;
}
void GoldOptions::applyVersus(cps2recomp::Machine &m) const {
    if(!valid())throw std::runtime_error("Invalid Gold game options");
    // Original 2CE6C0..2CE6EC: saved 1CB2/1CB3 to A5+D6E0/D6E1.
    m.Write8(0xFF56E1,versus[0]);m.Write8(0xFF56E0,versus[1]);
}
void GoldOptions::apply(cps2recomp::Machine &m) const {
    if(!valid())throw std::runtime_error("Invalid Gold game options");
    // Original PS2 file 2C96B4..2C9768. Rounds are stored as the selector
    // plus one; the other five selectors are copied without conversion.
    for(unsigned n=0;n<values.size();++n)m.Write8(addresses[n],values[n]+(n==4));
    m.Write8(0xFF8099,1);
    // Original PS2 flag readers 2C9BE0..2C9E80: eight bits at A5+D755
    // and six at A5+D756, with the recovered byte-lane XOR applied.
    m.Write8(0xFF5754,extra[0]);m.Write8(0xFF5757,extra[1]);
    // Original4B9768..4B97AC also copies the complete eight-byte Secret
    // version grid and a third raw Extra byte. Preserve every native bit.
    for(unsigned i=0;i<secret.size();++i)m.Write8((0xff5732u+i)^1u,secret[i]);
    m.Write8(0xff5756,nativeExtraTail);
}
std::string GoldOptions::encode() const {
    if(!valid())throw std::runtime_error("Invalid Gold game options");
    std::string out="ALPHAGOLD3\n";
    for(auto n:values)out+=std::to_string(n)+" ";
    for(auto n:extra)out+=std::to_string(n)+" ";
    for(auto n:versus)out+=std::to_string(n)+" ";
    for(auto n:secret)out+=std::to_string(n)+" ";out+=std::to_string(nativeExtraTail)+" ";
    return out+"\n";
}
GoldOptions GoldOptions::decode(std::string_view text) {
    if(text.size()>4096)throw std::runtime_error("Gold options file is too large");
    std::istringstream in{std::string(text)};std::string magic,tail;GoldOptions out;
    if(!(in>>magic)||(magic!="ALPHAGOLD1"&&magic!="ALPHAGOLD2"&&magic!="ALPHAGOLD3"))throw std::runtime_error("Invalid Gold options file");
    auto value=[&](uint8_t &n){unsigned v;if(!(in>>v)||v>255)throw std::runtime_error("Invalid Gold option value");n=v;};
    for(auto &n:out.values)value(n);for(auto &n:out.extra)value(n);
    if(magic!="ALPHAGOLD1")for(auto &n:out.versus)value(n);
    if(magic=="ALPHAGOLD3"){for(auto& n:out.secret)value(n);value(out.nativeExtraTail);}
    if(in>>tail||!out.valid())throw std::runtime_error("Invalid Gold option value");
    return out;
}
std::string Zero2AlphaOptions::encode() const {
    if(!valid())throw std::runtime_error("Invalid Zero2Alpha game options");
    auto out=Alpha2Options::encode();
    out.replace(0,std::string("ALPHA2RULES2").size(),"ALPHAZERO2RULES1");return out;
}
Zero2AlphaOptions Zero2AlphaOptions::decode(std::string_view text) {
    constexpr std::string_view magic="ALPHAZERO2RULES1";
    if(text.size()>4096||!text.starts_with(magic)||text.size()==magic.size()
        ||(text[magic.size()]!='\n'&&text[magic.size()]!=' '&&text[magic.size()]!='\r'&&text[magic.size()]!='\t'))
        throw std::runtime_error("Invalid Zero2Alpha options file");
    auto source=std::string(text);source.replace(0,magic.size(),"ALPHA2RULES2");
    Zero2AlphaOptions out;static_cast<Alpha2Options&>(out)=Alpha2Options::decode(source);
    if(!out.valid())throw std::runtime_error("Invalid Zero2Alpha game options");return out;
}
bool GameOptions::valid() const {
    for(unsigned n=0;n<values.size();++n)if(values[n]>maximum[n])return false;
    return true;
}
void GameOptions::applyAtMenu(cps2recomp::Machine &m,bool upper,bool hyper) const {
    // A mode's own initialization must retain its rules: training forces an
    // infinite timer; survival disables joining. Reapply only at the mode menu.
    if(m.Read16(0xFF8000)!=4)return;
    for(unsigned n=0;n<values.size();++n){
        if(hyper&&(n==5||n==6))continue; // original HYPER has one rounds selector and no JOIN IN option
        const uint32_t upperAddresses[]={0xFF4311,0xFF4310,0xFF43A6,0xFF43A9,0xFF43A8};
        const uint32_t hyperAddresses[]={0xFF4311,0xFF4310,0xFF43BB,0xFF43BA,0xFF43BD};
        const uint32_t at=hyper&&n>=7?hyperAddresses[n-7]:upper&&n>=7?upperAddresses[n-7]:addresses[n];
        uint8_t old=m.Read8(at);
        uint8_t value=n<9?values[n]:uint8_t((old&~maximum[n])|values[n]);
        if(value!=old)m.Write8(at,value);
    }
}
std::string GameOptions::encode() const {
    if(!valid())throw std::runtime_error("Invalid game options");
    std::string out="ALPHARULES1\n";
    for(auto n:values)out+=std::to_string(n)+" ";
    return out+"\n";
}
GameOptions GameOptions::decode(std::string_view text) {
    if(text.size()>4096)throw std::runtime_error("Game options file is too large");
    std::istringstream in{std::string(text)};std::string magic,extra;GameOptions out;
    if(!(in>>magic)||magic!="ALPHARULES1")throw std::runtime_error("Invalid game options file");
    for(auto &n:out.values){unsigned value;if(!(in>>value)||value>255)throw std::runtime_error("Invalid game options value");n=value;}
    if(in>>extra||!out.valid())throw std::runtime_error("Invalid game options value");
    return out;
}
bool AlphaOptions::valid() const {
    for(unsigned i=0;i<values.size();++i)if(values[i]>maximum[i])return false;
    return versus[0]<=1&&versus[1]<=1&&bgmVersion<=1;
}
void AlphaOptions::apply(cps2recomp::Machine& m) const {
    if(!valid())throw std::runtime_error("Invalid Alpha game options");
    // Original 3D9004..3D9118; native byte lanes are XOR-1 from PS2 RAM.
    for(unsigned i=0;i<values.size();++i)m.Write8(addresses[i],values[i]+(i==4));
    for(unsigned i=0;i<secret.size();++i)m.Write8((0xff4932u+i)^1u,secret[i]);
    for(unsigned i=0;i<extra.size();++i)m.Write8((0xff4952u+i)^1u,extra[i]);
    m.Write8(0xff81cf,bgmVersion);m.Write8(0xff8199,1);
}
void AlphaOptions::applyVersus(cps2recomp::Machine& m) const {
    if(!valid())throw std::runtime_error("Invalid Alpha game options");
    // Original 3DF220..3DF24C, saved 162/163 to A5+C8E0/C8E1.
    m.Write8(0xff48e1,versus[0]);m.Write8(0xff48e0,versus[1]);
}
std::string AlphaOptions::encode() const {
    if(!valid())throw std::runtime_error("Invalid Alpha game options");
    std::string s="ALPHA1RULES1\n";
    for(auto n:values)s+=std::to_string(n)+" ";for(auto n:extra)s+=std::to_string(n)+" ";
    for(auto n:versus)s+=std::to_string(n)+" ";for(auto n:secret)s+=std::to_string(n)+" ";
    return s+std::to_string(bgmVersion)+"\n";
}
AlphaOptions AlphaOptions::decode(std::string_view text) {
    if(text.size()>4096)throw std::runtime_error("Alpha options file is too large");
    std::istringstream in{std::string(text)};std::string magic,tail;AlphaOptions out;
    if(!(in>>magic)||magic!="ALPHA1RULES1")throw std::runtime_error("Invalid Alpha options file");
    auto read=[&](auto& list){for(auto& n:list){unsigned v;if(!(in>>v)||v>255)throw std::runtime_error("Invalid Alpha option value");n=v;}};
    read(out.values);read(out.extra);read(out.versus);read(out.secret);
    unsigned bgm;if(!(in>>bgm)||bgm>1)throw std::runtime_error("Invalid Alpha BGM choice");out.bgmVersion=bgm;
    if(in>>tail||!out.valid())throw std::runtime_error("Invalid Alpha option value");return out;
}

bool Alpha3Options::valid() const {
    for(unsigned i=0;i<values.size();++i)if(values[i]>maximum[i])return false;
    return versus[0]<=1&&versus[1]<=1;
}
void Alpha3Options::apply(cps2recomp::Machine& m) const {
    if(!valid())throw std::runtime_error("Invalid Alpha3 game options");
    // Original5799BC..579B14. Rounds are copied without a plus-one conversion.
    for(unsigned i=0;i<values.size();++i)m.Write8(addresses[i],values[i]);
    for(unsigned i=0;i<secret.size();++i)m.Write8((0xff4172u+i)^1u,secret[i]);
    for(unsigned i=0;i<extra.size();++i)m.Write8((0xff41a5u+i)^1u,extra[i]);
    m.Write8(0xff80ba,(secret[4]&128)?0:1);
    m.Write8(0xff8099,1);
}
void Alpha3Options::applyVersus(cps2recomp::Machine& m) const {
    if(!valid())throw std::runtime_error("Invalid Alpha3 game options");
    // Original580F08..580F38, independently executed source vectors.
    m.Write8(0xff4111,versus[0]);m.Write8(0xff4110,versus[1]);
}
std::string Alpha3Options::encode() const {
    if(!valid())throw std::runtime_error("Invalid Alpha3 game options");
    std::string s="ALPHA3NATIVE1\n";
    for(auto n:values)s+=std::to_string(n)+" ";s+=std::to_string(secondary)+" ";
    for(auto n:extra)s+=std::to_string(n)+" ";for(auto n:versus)s+=std::to_string(n)+" ";
    for(auto n:secret)s+=std::to_string(n)+" ";return s+"\n";
}
Alpha3Options Alpha3Options::decode(std::string_view text) {
    if(text.size()>4096)throw std::runtime_error("Alpha3 options file is too large");
    std::istringstream in{std::string(text)};std::string magic,tail;Alpha3Options out;
    if(!(in>>magic)||magic!="ALPHA3NATIVE1")throw std::runtime_error("Invalid Alpha3 options file");
    auto read=[&](auto& list){for(auto& n:list){unsigned v;if(!(in>>v)||v>255)throw std::runtime_error("Invalid Alpha3 option value");n=v;}};
    read(out.values);unsigned secondary;if(!(in>>secondary)||secondary>255)throw std::runtime_error("Invalid Alpha3 secondary value");out.secondary=secondary;
    read(out.extra);read(out.versus);read(out.secret);
    if(in>>tail||!out.valid())throw std::runtime_error("Invalid Alpha3 option value");return out;
}

bool UpperOptions::valid() const {
    for(unsigned i=0;i<values.size();++i)if(values[i]>maximum[i])return false;
    return versus[0]<=1&&versus[1]<=1;
}
void UpperOptions::apply(cps2recomp::Machine& m) const {
    if(!valid())throw std::runtime_error("Invalid Upper game options");
    // Original5F79BC..5F7B08. Rounds are copied without a plus-one conversion.
    for(unsigned i=0;i<values.size();++i)m.Write8(addresses[i],values[i]);
    for(unsigned i=0;i<secret.size();++i)m.Write8((0xff4372u+i)^1u,secret[i]);
    for(unsigned i=0;i<extra.size();++i)m.Write8((0xff43a7u+i)^1u,extra[i]);
    m.Write8(0xff80ba,(secret[4]&128)?0:1);
    m.Write8(0xff8099,1);
}
void UpperOptions::applyVersus(cps2recomp::Machine& m) const {
    if(!valid())throw std::runtime_error("Invalid Upper game options");
    // Original5FF328..5FF358, independently executed source vectors.
    m.Write8(0xff4311,versus[0]);m.Write8(0xff4310,versus[1]);
}
std::string UpperOptions::encode() const {
    if(!valid())throw std::runtime_error("Invalid Upper game options");
    std::string s="UPPERNATIVE1\n";
    for(auto n:values)s+=std::to_string(n)+" ";s+=std::to_string(secondary)+" ";
    for(auto n:extra)s+=std::to_string(n)+" ";for(auto n:versus)s+=std::to_string(n)+" ";
    for(auto n:secret)s+=std::to_string(n)+" ";return s+"\n";
}
UpperOptions UpperOptions::decode(std::string_view text) {
    if(text.size()>4096)throw std::runtime_error("Upper options file is too large");
    std::istringstream in{std::string(text)};std::string magic,tail;UpperOptions out;
    if(!(in>>magic)||magic!="UPPERNATIVE1")throw std::runtime_error("Invalid Upper options file");
    auto read=[&](auto& list){for(auto& n:list){unsigned v;if(!(in>>v)||v>255)throw std::runtime_error("Invalid Upper option value");n=v;}};
    read(out.values);unsigned secondary;if(!(in>>secondary)||secondary>255)throw std::runtime_error("Invalid Upper secondary value");out.secondary=secondary;
    read(out.extra);read(out.versus);read(out.secret);
    if(in>>tail||!out.valid())throw std::runtime_error("Invalid Upper option value");return out;
}

bool HyperOptions::valid()const{
    for(unsigned n=0;n<values.size();n++)if(values[n]>maximum[n])return false;
    return versus[0]<=1&&versus[1]<=1&&(secretMode==255||secretMode<=1);
}
void HyperOptions::apply(cps2recomp::Machine&m)const{
    if(!valid())throw std::runtime_error("Invalid Hyper game options");
    // Original218C48..218EB8, with byte-lane XOR and native word stores.
    for(unsigned n=0;n<values.size();n++)m.Write8(addresses[n],values[n]);
    m.Write8(0xff80de,opaqueSelectors[0]);m.Write8(0xff80a5,opaqueSelectors[1]);
    for(unsigned n=0;n<secret.size();n++)m.Write8((0xff4372u+n)^1u,secret[n]);
    for(unsigned n=0;n<extra.size();n++)m.Write8((0xff43bau+n)^1u,extra[n]);
    for(unsigned n=0;n<playerSecret.size();n++)m.Write8((0xff437cu+n)^1u,playerSecret[n]);
    for(unsigned n=0;n<2;n++)m.Write16(0xff43b0+n*2,playerMasks[n]);
    m.Write8(0xff43b5,secretMode);m.Write8(0xff80ba,(secret[4]&128)?0:1);m.Write8(0xff8099,1);
}
void HyperOptions::applyVersus(cps2recomp::Machine&m)const{
    if(!valid())throw std::runtime_error("Invalid Hyper game options");
    // Original21F9F8..21FA28; source values are copied without conversion.
    m.Write8(0xff4311,versus[0]);m.Write8(0xff4310,versus[1]);
}
std::string HyperOptions::encode()const{
    if(!valid())throw std::runtime_error("Invalid Hyper game options");
    std::string s="HYPERNATIVE1\n";
    auto append=[&](const auto&list){for(auto n:list)s+=std::to_string(n)+" ";};
    append(values);append(opaqueSelectors);s+=std::to_string(secondary)+" ";append(extra);append(versus);append(secret);append(playerSecret);append(playerMasks);s+=std::to_string(secretMode)+" ";return s+"\n";
}
HyperOptions HyperOptions::decode(std::string_view text){
    if(text.size()>4096)throw std::runtime_error("Hyper options file is too large");
    std::istringstream in{std::string(text)};std::string magic,tail;HyperOptions out;
    if(!(in>>magic)||magic!="HYPERNATIVE1")throw std::runtime_error("Invalid Hyper options file");
    auto read=[&](auto&list,unsigned maximum=255){for(auto&n:list){unsigned v;if(!(in>>v)||v>maximum)throw std::runtime_error("Invalid Hyper option value");n=v;}};
    read(out.values);read(out.opaqueSelectors);unsigned secondary;if(!(in>>secondary)||secondary>255)throw std::runtime_error("Invalid Hyper secondary value");out.secondary=secondary;
    read(out.extra);read(out.versus);read(out.secret);read(out.playerSecret);read(out.playerMasks,65535);unsigned mode;if(!(in>>mode)||mode>255)throw std::runtime_error("Invalid Hyper Secret mode");out.secretMode=mode;
    if(in>>tail||!out.valid())throw std::runtime_error("Invalid Hyper option value");return out;
}

bool GemFighterOptions::valid()const{
    for(unsigned n=0;n<values.size();n++)if(values[n]>maximum[n])return false;
    return versus[0]<=1&&versus[1]<=1;
}
void GemFighterOptions::apply(cps2recomp::Machine&m)const{
    if(!valid())throw std::runtime_error("Invalid Gem Fighter game options");
    // Original41F6E4..41F924; canonical source bytes become XOR-1 bus lanes.
    for(unsigned n=0;n<values.size();n++)m.Write8(addresses[n],values[n]+(n==4));
    for(unsigned n=0;n<secret.size();n++)m.Write8((0xff5462u+n)^1u,secret[n]);
    for(unsigned n=0;n<extra.size();n++)m.Write8((0xff548fu+n)^1u,extra[n]);
    for(unsigned word=0;word<2;word++)for(unsigned n=0;n<4;n++)
        m.Write8((0xff546cu+word*4+n)^1u,uint8_t(playerWords[word]>>(8*n)));
    m.Write8(0xff548c,nativeMode);m.Write8(0xff8119,1);
}
void GemFighterOptions::applyVersus(cps2recomp::Machine&m)const{
    if(!valid())throw std::runtime_error("Invalid Gem Fighter game options");
    // Original427910..427940 copies saved1DC2/1DC3 to sourceD410/D411.
    m.Write8(0xff5411,versus[0]);m.Write8(0xff5410,versus[1]);
}
std::string GemFighterOptions::encode()const{
    if(!valid())throw std::runtime_error("Invalid Gem Fighter game options");
    std::string text="GEMNATIVE1\n";
    auto append=[&](const auto& list){for(auto value:list)text+=std::to_string(value)+" ";};
    append(values);append(extra);append(versus);append(secret);append(playerWords);
    return text+std::to_string(nativeMode)+"\n";
}
GemFighterOptions GemFighterOptions::decode(std::string_view text){
    if(text.size()>4096)throw std::runtime_error("Gem Fighter options file is too large");
    std::istringstream input{std::string(text)};std::string magic,tail;GemFighterOptions out;
    if(!(input>>magic)||magic!="GEMNATIVE1")throw std::runtime_error("Invalid Gem Fighter options file");
    auto bytes=[&](auto& list){for(auto& value:list){unsigned n;if(!(input>>n)||n>255)throw std::runtime_error("Invalid Gem Fighter option byte");value=n;}};
    bytes(out.values);bytes(out.extra);bytes(out.versus);bytes(out.secret);
    for(auto& value:out.playerWords){uint64_t n;if(!(input>>n)||n>0xffffffffull)throw std::runtime_error("Invalid Gem Fighter option word");value=uint32_t(n);}
    unsigned mode;if(!(input>>mode)||mode>255)throw std::runtime_error("Invalid Gem Fighter control byte");out.nativeMode=mode;
    if(input>>tail||!out.valid())throw std::runtime_error("Invalid Gem Fighter option value");return out;
}

}
