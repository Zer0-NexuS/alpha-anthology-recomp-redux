#include "original_save.h"
#include "original_asset_identity.h"
#include "original_display.h"
#include <sodium.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <cstdlib>
#include <stdexcept>

namespace alpha::native_options {
namespace {
constexpr unsigned imageSize = 0x3000;
constexpr unsigned headerSize = 80;

void validateImage(std::span<const uint8_t> image) {
    if (image.size() != imageSize) throw std::runtime_error("Original native save has an invalid size");
    // Original Gold Display Adjust4B7120: signed offsets-16..16,
    // sharpness0..16, filter0/1 and independent ratios90..100.
    originalDisplayFields(image);
    if (image[6] > 1 || image[7] > 15 || image[8] > 15 || image[9] > 1)
        throw std::runtime_error("Original native sound/save setting is invalid");
    for (unsigned index = 0x10; index < 0xa0; ++index)
        if (image[index] > 17) throw std::runtime_error("Original native controller assignment is invalid");
}

std::array<uint8_t, 32> sourceIdentity() {
    std::array<uint8_t, 32> result;
    if (sodium_hex2bin(result.data(), result.size(), originalMenuAssets[4].sha256, 64,
                       nullptr, nullptr, nullptr))
        throw std::runtime_error("Original save source identity is invalid");
    return result;
}
}

GemFighterOptions gemfighterSettingsFromImage(std::span<const uint8_t> image){
    validateImage(image);GemFighterOptions settings;
    for(unsigned n=0x70;n<0x80;n++)if(image[n]>7)throw std::runtime_error("Original Gem Fighter controller assignment is invalid");
    std::copy_n(image.begin()+0x1dbc,6,settings.values.begin());
    std::copy_n(image.begin()+0x1dc2,2,settings.versus.begin());
    std::copy_n(image.begin()+0x1dc6,3,settings.extra.begin());
    std::copy_n(image.begin()+0x1dcc,8,settings.secret.begin());settings.nativeMode=image[0x1dcb];
    for(unsigned word=0;word<2;word++)for(unsigned n=0;n<4;n++)
        settings.playerWords[word]|=uint32_t(image[0x124+word*4+n])<<(8*n);
    if(!settings.valid())throw std::runtime_error("Original Gem Fighter settings are invalid");return settings;
}
void writeGemFighterSettings(std::span<uint8_t> image,const GemFighterOptions& settings){
    validateImage(image);if(!settings.valid())throw std::runtime_error("Gem Fighter settings are invalid");
    for(unsigned n=0x70;n<0x80;n++)if(image[n]>7)throw std::runtime_error("Original Gem Fighter controller assignment is invalid");
    std::copy(settings.values.begin(),settings.values.end(),image.begin()+0x1dbc);
    std::copy(settings.versus.begin(),settings.versus.end(),image.begin()+0x1dc2);
    std::copy(settings.extra.begin(),settings.extra.end(),image.begin()+0x1dc6);
    std::copy(settings.secret.begin(),settings.secret.end(),image.begin()+0x1dcc);image[0x1dcb]=settings.nativeMode;
    for(unsigned word=0;word<2;word++)for(unsigned n=0;n<4;n++)image[0x124+word*4+n]=settings.playerWords[word]>>(8*n);
}
std::array<uint8_t,160> gemfighterRecordsFromImage(std::span<const uint8_t> image){
    validateImage(image);std::array<uint8_t,160> records;
    std::copy_n(image.begin()+0x1dec,records.size(),records.begin());return records;
}
void writeGemFighterRecords(std::span<uint8_t> image,std::span<const uint8_t> records){
    validateImage(image);if(records.size()!=160)throw std::runtime_error("Original Gem Fighter record size differs");
    std::copy(records.begin(),records.end(),image.begin()+0x1dec);
}

HyperOptions hyperSettingsFromImage(std::span<const uint8_t> image){
    validateImage(image);HyperOptions settings;
    std::copy_n(image.begin()+0x1f9c,5,settings.values.begin());
    std::copy_n(image.begin()+0x1fa1,2,settings.opaqueSelectors.begin());settings.secondary=image[0x1fa3];
    std::copy_n(image.begin()+0x1fa4,2,settings.versus.begin());
    std::copy_n(image.begin()+0x1fa6,3,settings.extra.begin());settings.secretMode=image[0x1fab];
    std::copy_n(image.begin()+0x1fac,8,settings.secret.begin());
    std::copy_n(image.begin()+0x134,32,settings.playerSecret.begin());
    for(unsigned n=0;n<2;n++)settings.playerMasks[n]=image[0x158+n*2]|uint16_t(image[0x159+n*2])<<8;
    if(!settings.valid())throw std::runtime_error("Original Hyper settings are invalid");return settings;
}
void writeHyperSettings(std::span<uint8_t> image,const HyperOptions& settings){
    validateImage(image);if(!settings.valid())throw std::runtime_error("Hyper settings are invalid");
    std::copy(settings.values.begin(),settings.values.end(),image.begin()+0x1f9c);
    std::copy(settings.opaqueSelectors.begin(),settings.opaqueSelectors.end(),image.begin()+0x1fa1);image[0x1fa3]=settings.secondary;
    std::copy(settings.versus.begin(),settings.versus.end(),image.begin()+0x1fa4);
    std::copy(settings.extra.begin(),settings.extra.end(),image.begin()+0x1fa6);image[0x1fab]=settings.secretMode;
    std::copy(settings.secret.begin(),settings.secret.end(),image.begin()+0x1fac);
    std::copy(settings.playerSecret.begin(),settings.playerSecret.end(),image.begin()+0x134);
    for(unsigned n=0;n<2;n++){image[0x158+n*2]=settings.playerMasks[n];image[0x159+n*2]=settings.playerMasks[n]>>8;}
}

UpperOptions upperSettingsFromImage(std::span<const uint8_t> image) {
    validateImage(image);UpperOptions settings;
    std::copy_n(image.begin()+0xf5c,7,settings.values.begin());settings.secondary=image[0xf63];
    std::copy_n(image.begin()+0xf64,2,settings.versus.begin());
    std::copy_n(image.begin()+0xf66,3,settings.extra.begin());
    std::copy_n(image.begin()+0xf6c,8,settings.secret.begin());
    if(!settings.valid())throw std::runtime_error("Original Upper save settings are invalid");return settings;
}
void writeUpperSettings(std::span<uint8_t> image,const UpperOptions& settings) {
    validateImage(image);if(!settings.valid())throw std::runtime_error("Upper settings are invalid");
    std::copy(settings.values.begin(),settings.values.end(),image.begin()+0xf5c);image[0xf63]=settings.secondary;
    std::copy(settings.versus.begin(),settings.versus.end(),image.begin()+0xf64);
    std::copy(settings.extra.begin(),settings.extra.end(),image.begin()+0xf66);
    std::copy(settings.secret.begin(),settings.secret.end(),image.begin()+0xf6c);
}
std::array<uint8_t,3360> upperRecordsFromImage(std::span<const uint8_t> image) {
    validateImage(image);std::array<uint8_t,3360> result;
    std::copy_n(image.begin()+0xf8c,result.size(),result.begin());
    // Original import5F7B20..5F7D00 ignores saved marks and replaces each
    // class index. Canonical host records use the same normalized metadata.
    for(unsigned row=0;row<210;++row){result[row*16+12]=0;result[row*16+15]=row/35;}
    return result;
}
void writeUpperRecords(std::span<uint8_t> image,std::span<const uint8_t> records) {
    validateImage(image);if(records.size()!=3360)throw std::runtime_error("Original Upper record size differs");
    std::copy(records.begin(),records.end(),image.begin()+0xf8c);
    // Original exporter5F7EDC..5F7FF8 stores two105-record groups, then
    // normalizes their class bytes and clears transient marks in the save.
    for(unsigned row=0;row<210;++row){image[0xf8c+row*16+12]=0;image[0xf8c+row*16+15]=row/35;}
}

Alpha3Options alpha3SettingsFromImage(std::span<const uint8_t> image) {
    validateImage(image);Alpha3Options settings;
    std::copy_n(image.begin()+0x33c,7,settings.values.begin());settings.secondary=image[0x343];
    std::copy_n(image.begin()+0x344,2,settings.versus.begin());
    std::copy_n(image.begin()+0x346,3,settings.extra.begin());
    std::copy_n(image.begin()+0x34c,8,settings.secret.begin());
    if(!settings.valid())throw std::runtime_error("Original Alpha3 save settings are invalid");return settings;
}
void writeAlpha3Settings(std::span<uint8_t> image,const Alpha3Options& settings) {
    validateImage(image);if(!settings.valid())throw std::runtime_error("Alpha3 settings are invalid");
    std::copy(settings.values.begin(),settings.values.end(),image.begin()+0x33c);image[0x343]=settings.secondary;
    std::copy(settings.versus.begin(),settings.versus.end(),image.begin()+0x344);
    std::copy(settings.extra.begin(),settings.extra.end(),image.begin()+0x346);
    std::copy(settings.secret.begin(),settings.secret.end(),image.begin()+0x34c);
}
std::array<uint8_t,2784> alpha3RecordsFromImage(std::span<const uint8_t> image) {
    validateImage(image);std::array<uint8_t,2784> result;
    std::copy_n(image.begin()+0x36c,result.size(),result.begin());
    // Original import579B2C..579D94 ignores saved marks and replaces each
    // class index. Canonical host records use the same normalized metadata.
    for(unsigned row=0;row<174;++row){result[row*16+12]=0;result[row*16+15]=row/29;}
    return result;
}
void writeAlpha3Records(std::span<uint8_t> image,std::span<const uint8_t> records) {
    validateImage(image);if(records.size()!=2784)throw std::runtime_error("Original Alpha3 record size differs");
    std::copy(records.begin(),records.end(),image.begin()+0x36c);
    // Original exporter57A290..57A3E8 stores two87-record groups, then
    // normalizes their class bytes and clears transient marks in the save.
    for(unsigned row=0;row<174;++row){image[0x36c+row*16+12]=0;image[0x36c+row*16+15]=row/29;}
}

AlphaOptions alphaSettingsFromImage(std::span<const uint8_t> image) {
    validateImage(image);AlphaOptions settings;
    std::copy_n(image.begin()+0x15c,6,settings.values.begin());
    std::copy_n(image.begin()+0x162,2,settings.versus.begin());settings.bgmVersion=image[0x164];
    std::copy_n(image.begin()+0x166,3,settings.extra.begin());
    std::copy_n(image.begin()+0x16c,8,settings.secret.begin());
    if(!settings.valid())throw std::runtime_error("Original Alpha save settings are invalid");
    return settings;
}
void writeAlphaSettings(std::span<uint8_t> image,const AlphaOptions& settings) {
    validateImage(image);
    if(!settings.valid())throw std::runtime_error("Alpha settings are invalid");
    std::copy(settings.values.begin(),settings.values.end(),image.begin()+0x15c);
    std::copy(settings.versus.begin(),settings.versus.end(),image.begin()+0x162);image[0x164]=settings.bgmVersion;
    std::copy(settings.extra.begin(),settings.extra.end(),image.begin()+0x166);
    std::copy(settings.secret.begin(),settings.secret.end(),image.begin()+0x16c);
}
std::array<uint8_t,160> alphaRecordsFromImage(std::span<const uint8_t> image) {
    validateImage(image);std::array<uint8_t,160> result;
    std::copy_n(image.begin()+0x18c,result.size(),result.begin());return result;
}
void writeAlphaRecords(std::span<uint8_t> image,std::span<const uint8_t> records) {
    validateImage(image);
    if(records.size()!=160)throw std::runtime_error("Original Alpha record size differs");
    std::copy(records.begin(),records.end(),image.begin()+0x18c);
}

GoldOptions goldSettingsFromImage(std::span<const uint8_t> image) {
    validateImage(image);
    GoldOptions settings;
    std::copy_n(image.begin() + 0x1cac, settings.values.size(), settings.values.begin());
    std::copy_n(image.begin() + 0x1cb2, settings.versus.size(), settings.versus.begin());
    std::copy_n(image.begin() + 0x1cb6, settings.extra.size(), settings.extra.begin());
    settings.nativeExtraTail=image[0x1cb8];
    std::copy_n(image.begin()+0x1cbc,settings.secret.size(),settings.secret.begin());
    if (!settings.valid()) throw std::runtime_error("Original Gold save settings are invalid");
    return settings;
}

Alpha2Options alpha2SettingsFromImage(std::span<const uint8_t> image) {
    validateImage(image);Alpha2Options settings;
    std::copy_n(image.begin()+0x1e8c,6,settings.values.begin());
    std::copy_n(image.begin()+0x1e92,2,settings.versus.begin());
    std::copy_n(image.begin()+0x1e96,3,settings.extra.begin());
    std::copy_n(image.begin()+0x1e9c,8,settings.secret.begin());
    if(!settings.valid())throw std::runtime_error("Original Alpha2 save settings are invalid");
    return settings;
}

void writeAlpha2Settings(std::span<uint8_t> image,const Alpha2Options& settings) {
    validateImage(image);
    if(!settings.valid())throw std::runtime_error("Alpha2 settings are invalid");
    std::copy(settings.values.begin(),settings.values.end(),image.begin()+0x1e8c);
    std::copy(settings.versus.begin(),settings.versus.end(),image.begin()+0x1e92);
    std::copy(settings.extra.begin(),settings.extra.end(),image.begin()+0x1e96);
    std::copy(settings.secret.begin(),settings.secret.end(),image.begin()+0x1e9c);
}

std::array<uint8_t,225> alpha2RecordsFromImage(std::span<const uint8_t> image) {
    validateImage(image);std::array<uint8_t,225> result;
    std::copy_n(image.begin()+0x1ebc,224,result.begin());result[224]=image[0x1e9a];
    return result;
}

void writeAlpha2Records(std::span<uint8_t> image,std::span<const uint8_t> records) {
    validateImage(image);
    if(records.size()!=225)throw std::runtime_error("Original Alpha2 record size differs");
    std::copy_n(records.begin(),224,image.begin()+0x1ebc);image[0x1e9a]=records[224];
}

Zero2AlphaOptions zero2alphaSettingsFromImage(std::span<const uint8_t> image) {
    validateImage(image);Zero2AlphaOptions settings;
    std::copy_n(image.begin()+0xe4c,6,settings.values.begin());
    std::copy_n(image.begin()+0xe52,2,settings.versus.begin());
    std::copy_n(image.begin()+0xe56,3,settings.extra.begin());
    std::copy_n(image.begin()+0xe5c,8,settings.secret.begin());
    if(!settings.valid())throw std::runtime_error("Original Zero2Alpha save settings are invalid");
    return settings;
}

void writeZero2AlphaSettings(std::span<uint8_t> image,const Zero2AlphaOptions& settings) {
    validateImage(image);
    if(!settings.valid())throw std::runtime_error("Zero2Alpha settings are invalid");
    std::copy(settings.values.begin(),settings.values.end(),image.begin()+0xe4c);
    std::copy(settings.versus.begin(),settings.versus.end(),image.begin()+0xe52);
    std::copy(settings.extra.begin(),settings.extra.end(),image.begin()+0xe56);
    std::copy(settings.secret.begin(),settings.secret.end(),image.begin()+0xe5c);
}

std::array<uint8_t,225> zero2alphaRecordsFromImage(std::span<const uint8_t> image) {
    validateImage(image);std::array<uint8_t,225> result;
    std::copy_n(image.begin()+0xe7c,224,result.begin());result[224]=image[0xe5a];
    return result;
}

void writeZero2AlphaRecords(std::span<uint8_t> image,std::span<const uint8_t> records) {
    validateImage(image);
    if(records.size()!=225)throw std::runtime_error("Original Zero2Alpha record size differs");
    std::copy_n(records.begin(),224,image.begin()+0xe7c);image[0xe5a]=records[224];
}

void writeGoldSettings(std::span<uint8_t> image, const GoldOptions& settings) {
    validateImage(image);
    if (!settings.valid()) throw std::runtime_error("Gold settings are invalid");
    std::copy(settings.values.begin(), settings.values.end(), image.begin() + 0x1cac);
    std::copy(settings.versus.begin(), settings.versus.end(), image.begin() + 0x1cb2);
    std::copy(settings.extra.begin(), settings.extra.end(), image.begin() + 0x1cb6);
    image[0x1cb8]=settings.nativeExtraTail;
    std::copy(settings.secret.begin(),settings.secret.end(),image.begin()+0x1cbc);
}

std::array<uint8_t,225> goldRecordsFromImage(std::span<const uint8_t> image) {
    validateImage(image);
    std::array<uint8_t,225> result;
    // Original Gold exporter4B9AC0..4B9BC0: three record groups and the
    // shared record count. All remaining anthology save bytes stay intact.
    std::copy_n(image.begin()+0x1cdc,224,result.begin());
    result[224]=image[0x1cba];
    return result;
}

void writeGoldRecords(std::span<uint8_t> image,std::span<const uint8_t> records) {
    validateImage(image);
    if(records.size()!=225)throw std::runtime_error("Original Gold record size differs");
    std::copy_n(records.begin(),224,image.begin()+0x1cdc);
    image[0x1cba]=records[224];
}

std::vector<uint8_t> encodeOriginalSave(std::span<const uint8_t> image) {
    validateImage(image);
    goldSettingsFromImage(image);
    alpha2SettingsFromImage(image);
    zero2alphaSettingsFromImage(image);
    alphaSettingsFromImage(image);
    alpha3SettingsFromImage(image);
    upperSettingsFromImage(image);
    const auto identity = sourceIdentity();
    std::vector<uint8_t> bytes(headerSize + image.size());
    std::memcpy(bytes.data(), "AANOPT01", 8);
    bytes[8] = 1;
    bytes[12] = imageSize & 255;
    bytes[13] = imageSize >> 8;
    std::copy(identity.begin(), identity.end(), bytes.begin() + 16);
    crypto_hash_sha256(bytes.data() + 48, image.data(), image.size());
    std::copy(image.begin(), image.end(), bytes.begin() + headerSize);
    return bytes;
}

void requireOriginalSaveOwner(const OriginalSaveDocument& doc,OriginalSaveOwner owner){
    if(doc.owner!=owner)throw OriginalSaveFormatError("Native save belongs to another game");
}
std::vector<uint8_t> encodeOriginalSaveDocument(const OriginalSaveDocument& doc){
    if(doc.policyFlags&~upperDefaultsApplied||uint32_t(doc.owner)>2
        ||(doc.owner==OriginalSaveOwner::Alpha3&&doc.policyFlags))throw OriginalSaveFormatError("Unknown original save owner or policy");
    auto bytes=encodeOriginalSave(doc.image);
    const unsigned prefix=doc.owner!=OriginalSaveOwner::Shared?8:doc.policyFlags?4:0;
    if(!prefix)return bytes;
    bytes.resize(headerSize+prefix+imageSize);bytes[8]=prefix==8?3:2;
    bytes[12]=(imageSize+prefix)&255;bytes[13]=(imageSize+prefix)>>8;
    auto put=[&](unsigned at,uint32_t value){for(unsigned n=0;n<4;++n)bytes[at+n]=value>>(8*n);};
    if(prefix==8)put(headerSize,uint32_t(doc.owner));put(headerSize+prefix-4,doc.policyFlags);
    std::copy(doc.image.begin(),doc.image.end(),bytes.begin()+headerSize+prefix);
    crypto_hash_sha256(bytes.data()+48,bytes.data()+headerSize,bytes.size()-headerSize);return bytes;
}
OriginalSaveDocument decodeOriginalSaveDocument(std::span<const uint8_t> bytes)try{
    const auto identity=sourceIdentity();
    if(bytes.size()<headerSize||std::memcmp(bytes.data(),"AANOPT01",8)
        ||bytes[8]<1||bytes[8]>3||bytes[9]||bytes[10]||bytes[11]
        ||bytes[14]||bytes[15]||!std::equal(identity.begin(),identity.end(),bytes.begin()+16))
        throw OriginalSaveFormatError("Original native save identity or format differs");
    const unsigned prefix=bytes[8]==3?8:bytes[8]==2?4:0,payload=imageSize+prefix;
    if(bytes.size()!=headerSize+payload||bytes[12]!=(payload&255)||bytes[13]!=(payload>>8))throw OriginalSaveFormatError("Original native save payload size differs");
    std::array<uint8_t,32> digest;crypto_hash_sha256(digest.data(),bytes.data()+headerSize,payload);
    if(!std::equal(digest.begin(),digest.end(),bytes.begin()+48))throw OriginalSaveFormatError("Original native save checksum differs");
    OriginalSaveDocument doc;
    auto get=[&](unsigned at){uint32_t v=0;for(unsigned n=0;n<4;++n)v|=uint32_t(bytes[at+n])<<(8*n);return v;};
    if(prefix==8){const auto owner=get(headerSize);if(owner<1||owner>2)throw OriginalSaveFormatError("Unknown native save owner");doc.owner=OriginalSaveOwner(owner);}
    if(prefix)doc.policyFlags=get(headerSize+prefix-4);
    if(doc.policyFlags&~upperDefaultsApplied||(doc.owner==OriginalSaveOwner::Alpha3&&doc.policyFlags))throw OriginalSaveFormatError("Unknown original save policy for this title");
    const auto image=bytes.subspan(headerSize+prefix);
    validateImage(image);goldSettingsFromImage(image);alpha2SettingsFromImage(image);zero2alphaSettingsFromImage(image);
    alphaSettingsFromImage(image);alpha3SettingsFromImage(image);upperSettingsFromImage(image);
    doc.image.assign(image.begin(),image.end());return doc;
}catch(const OriginalSaveFormatError&){throw;}catch(const std::runtime_error&e){throw OriginalSaveFormatError(e.what());}
void applyUpperDefaultPolicy(OriginalSaveDocument& doc){
    if(doc.policyFlags&~upperDefaultsApplied)throw OriginalSaveFormatError("Unknown original save policy");
    if(doc.owner==OriginalSaveOwner::Alpha3)throw OriginalSaveFormatError("Upper defaults cannot modify Alpha3 saves");
    upperSettingsFromImage(doc.image);
    if(!(doc.policyFlags&upperDefaultsApplied)){
        doc.image[0xf71]|=1;doc.policyFlags|=upperDefaultsApplied;
    }
}
std::vector<uint8_t> decodeOriginalSave(std::span<const uint8_t> bytes){return decodeOriginalSaveDocument(bytes).image;}

}
