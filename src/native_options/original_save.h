#pragma once
#include "../game_options.h"
#include <span>
#include <vector>
#include <array>
#include <stdexcept>

namespace alpha::native_options {

GemFighterOptions gemfighterSettingsFromImage(std::span<const uint8_t>);
void writeGemFighterSettings(std::span<uint8_t>,const GemFighterOptions&);
std::array<uint8_t,160> gemfighterRecordsFromImage(std::span<const uint8_t>);
void writeGemFighterRecords(std::span<uint8_t>,std::span<const uint8_t>);

HyperOptions hyperSettingsFromImage(std::span<const uint8_t>);
void writeHyperSettings(std::span<uint8_t>,const HyperOptions&);

UpperOptions upperSettingsFromImage(std::span<const uint8_t>);
void writeUpperSettings(std::span<uint8_t>,const UpperOptions&);
std::array<uint8_t,3360> upperRecordsFromImage(std::span<const uint8_t>);
void writeUpperRecords(std::span<uint8_t>,std::span<const uint8_t>);
Alpha3Options alpha3SettingsFromImage(std::span<const uint8_t>);
void writeAlpha3Settings(std::span<uint8_t>,const Alpha3Options&);
std::array<uint8_t,2784> alpha3RecordsFromImage(std::span<const uint8_t>);
void writeAlpha3Records(std::span<uint8_t>,std::span<const uint8_t>);
AlphaOptions alphaSettingsFromImage(std::span<const uint8_t>);
void writeAlphaSettings(std::span<uint8_t>,const AlphaOptions&);
std::array<uint8_t,160> alphaRecordsFromImage(std::span<const uint8_t>);
void writeAlphaRecords(std::span<uint8_t>,std::span<const uint8_t>);
GoldOptions goldSettingsFromImage(std::span<const uint8_t>);
void writeGoldSettings(std::span<uint8_t>, const GoldOptions&);
Alpha2Options alpha2SettingsFromImage(std::span<const uint8_t>);
void writeAlpha2Settings(std::span<uint8_t>, const Alpha2Options&);
std::array<uint8_t,225> alpha2RecordsFromImage(std::span<const uint8_t>);
void writeAlpha2Records(std::span<uint8_t>,std::span<const uint8_t>);
Zero2AlphaOptions zero2alphaSettingsFromImage(std::span<const uint8_t>);
void writeZero2AlphaSettings(std::span<uint8_t>,const Zero2AlphaOptions&);
std::array<uint8_t,225> zero2alphaRecordsFromImage(std::span<const uint8_t>);
void writeZero2AlphaRecords(std::span<uint8_t>,std::span<const uint8_t>);
std::array<uint8_t,225> goldRecordsFromImage(std::span<const uint8_t>);
void writeGoldRecords(std::span<uint8_t>,std::span<const uint8_t>);
// Document metadata is outside the unchanged original0x3000-byte image.
class OriginalSaveFormatError:public std::runtime_error{public:using std::runtime_error::runtime_error;};
inline constexpr uint32_t upperDefaultsApplied=1;
enum class OriginalSaveOwner:uint32_t {Shared=0,Alpha3=1,Upper=2};
struct OriginalSaveDocument {
    std::vector<uint8_t> image;
    uint32_t policyFlags=0;
    OriginalSaveOwner owner=OriginalSaveOwner::Shared;
    bool operator==(const OriginalSaveDocument&)const=default;
};
std::vector<uint8_t> encodeOriginalSaveDocument(const OriginalSaveDocument&);
OriginalSaveDocument decodeOriginalSaveDocument(std::span<const uint8_t>);
void applyUpperDefaultPolicy(OriginalSaveDocument&);
void requireOriginalSaveOwner(const OriginalSaveDocument&,OriginalSaveOwner);
std::vector<uint8_t> encodeOriginalSave(std::span<const uint8_t>);
std::vector<uint8_t> decodeOriginalSave(std::span<const uint8_t>);

}
