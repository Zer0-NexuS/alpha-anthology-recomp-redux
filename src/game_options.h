#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace cps2recomp { class Machine; }
namespace alpha {
// Native equivalents of Anthology's PS2 option-copy service. Byte addresses
// follow the recovered program's XOR-1 byte layout, not the arcade layout.
struct GameOptions {
    std::array<uint8_t,12> values{4,1,1,2,1,1,1,0,0,0,0,0};
    static constexpr std::array<uint32_t,12> addresses{
        0xFF80A1,0xFF80A0,0xFF80A3,0xFF80A2,0xFF80DF,0xFF80DE,
        0xFF80A5,0xFF4111,0xFF4110,0xFF41A4,0xFF41A7,0xFF41A6};
    static constexpr std::array<uint8_t,12> maximum{7,3,4,4,2,2,1,1,1,0x3F,0x3F,0x1F};
    bool valid() const;
    void applyAtMenu(cps2recomp::Machine &,bool upper=false,bool hyper=false) const;
    std::string encode() const;
    static GameOptions decode(std::string_view);
    bool operator==(const GameOptions &) const=default;
};
// Gold's PS2 option service is a different contract from Alpha 3's. Keep it
// separate until its exact initialization call is wired into the frontend.
struct GoldOptions {
    std::array<uint8_t,6> values{4,1,1,2,1,0};
    std::array<uint8_t,2> extra{};
    std::array<uint8_t,2> versus{};
    std::array<uint8_t,8> secret{};
    uint8_t nativeExtraTail=0;
    static constexpr std::array<uint8_t,6> maximum{7,3,4,4,2,1};
    static constexpr std::array<uint32_t,6> addresses{
        0xFF80A1,0xFF80A0,0xFF80A3,0xFF80A2,0xFF80A5,0xFF80BA};
    bool valid() const;
    void apply(cps2recomp::Machine &) const;
    void applyVersus(cps2recomp::Machine &) const;
    std::string encode() const;
    static GoldOptions decode(std::string_view);
    bool operator==(const GoldOptions &) const=default;
};
// Alpha2 e543 keeps its own six selectors, three saved flag bytes and two
// versus selectors. Its fifteen native flags differ from Gold's fourteen.
struct Alpha2Options {
    std::array<uint8_t,6> values{4,1,1,2,1,0};
    std::array<uint8_t,3> extra{};
    std::array<uint8_t,2> versus{};
    std::array<uint8_t,8> secret{};
    static constexpr auto maximum=GoldOptions::maximum;
    static constexpr auto addresses=GoldOptions::addresses;
    bool valid() const;
    void apply(cps2recomp::Machine &) const;
    void applyVersus(cps2recomp::Machine &) const;
    std::string encode() const;
    static Alpha2Options decode(std::string_view);
    bool operator==(const Alpha2Options &)const=default;
};
// Original e348 uses the same native selector/flag contract as e543, with
// an independent saved-image region, configuration identity and instance.
struct Zero2AlphaOptions : Alpha2Options {
    bool valid() const {return Alpha2Options::valid()&&extra[1]<=0x3f;}
    std::string encode() const;
    static Zero2AlphaOptions decode(std::string_view);
    bool operator==(const Zero2AlphaOptions&) const=default;
};
// Original e206 has its own scalar range, native RAM, three Extra bytes,
// eight Secret bytes and CPS2/CPS1 BGM selection. Preserve opaque Extra high
// bits because the original copies all three bytes and exposes 21 low bits.
struct AlphaOptions {
    std::array<uint8_t,6> values{1,1,1,3,1,0};
    std::array<uint8_t,3> extra{};
    std::array<uint8_t,2> versus{};
    std::array<uint8_t,8> secret{};
    uint8_t bgmVersion=0; // Original menu: 0=CPS2, 1=CPS1.
    static constexpr std::array<uint8_t,6> maximum{7,3,4,3,2,1};
    static constexpr std::array<uint32_t,6> addresses{
        0xFF81A1,0xFF81A0,0xFF81A3,0xFF81A2,0xFF81A5,0xFF81BA};
    bool valid() const;
    void apply(cps2recomp::Machine&) const;
    void applyVersus(cps2recomp::Machine&) const;
    std::string encode() const;
    static AlphaOptions decode(std::string_view);
    bool operator==(const AlphaOptions&) const=default;
};

// Original e253 has seven selectors, two versus selectors, three opaque Extra
// bytes and eight Secret bytes. Saved343 is copied, then nativeBB is derived
// from Secret[4]&128 by the original5721B0/579ADC sequence.
struct Alpha3Options {
    std::array<uint8_t,7> values{4,1,1,2,1,1,1};
    uint8_t secondary=0;
    std::array<uint8_t,3> extra{};
    std::array<uint8_t,2> versus{};
    std::array<uint8_t,8> secret{};
    static constexpr std::array<uint8_t,7> maximum{7,3,4,4,2,2,1};
    static constexpr std::array<uint32_t,7> addresses{
        0xFF80A1,0xFF80A0,0xFF80A3,0xFF80A2,0xFF80DF,0xFF80DE,0xFF80A5};
    bool valid() const;
    void apply(cps2recomp::Machine&) const;
    void applyVersus(cps2recomp::Machine&) const;
    std::string encode() const;
    static Alpha3Options decode(std::string_view);
    bool operator==(const Alpha3Options&) const=default;
};

// Original e350 owns distinct Secret/Extra/versus addresses and identity.
struct UpperOptions {
    std::array<uint8_t,7> values{4,1,1,2,1,1,1};
    uint8_t secondary=0;
    std::array<uint8_t,3> extra{};
    std::array<uint8_t,2> versus{};
    std::array<uint8_t,8> secret{0,0,0,0,0,1,0,0}; // Owner default: original Upper logo Arrow ON.
    static constexpr std::array<uint8_t,7> maximum{7,3,4,4,2,2,1};
    static constexpr std::array<uint32_t,7> addresses{
        0xFF80A1,0xFF80A0,0xFF80A3,0xFF80A2,0xFF80DF,0xFF80DE,0xFF80A5};
    bool valid() const;
    void apply(cps2recomp::Machine&) const;
    void applyVersus(cps2recomp::Machine&) const;
    std::string encode() const;
    static UpperOptions decode(std::string_view);
    bool operator==(const UpperOptions&) const=default;
};

// Hyper e544 exposes five scalars and keeps two other source bytes opaque.
// Its extended per-player Secret data is distinct from Alpha3/Upper.
struct HyperOptions {
    std::array<uint8_t,5> values{4,1,1,2,1};
    std::array<uint8_t,2> opaqueSelectors{1,1};
    uint8_t secondary=0;
    std::array<uint8_t,3> extra{};
    std::array<uint8_t,2> versus{};
    std::array<uint8_t,8> secret{};
    std::array<uint8_t,32> playerSecret{};
    std::array<uint16_t,2> playerMasks{};
    uint8_t secretMode=255;
    static constexpr std::array<uint8_t,5> maximum{7,3,4,4,2};
    static constexpr std::array<uint32_t,5> addresses{0xFF80A1,0xFF80A0,0xFF80A3,0xFF80A2,0xFF80DF};
    bool valid()const;
    void apply(cps2recomp::Machine&)const;
    void applyVersus(cps2recomp::Machine&)const;
    std::string encode()const;
    static HyperOptions decode(std::string_view);
    bool operator==(const HyperOptions&)const=default;
};

// Original e536 has three attack buttons and its own saved/native layout.
// Keep the two raw32-bit words and signed-dispatch control byte losslessly.
struct GemFighterOptions {
    std::array<uint8_t,6> values{4,1,0,4,1,1};
    std::array<uint8_t,3> extra{};
    std::array<uint8_t,2> versus{};
    std::array<uint8_t,8> secret{};
    std::array<uint32_t,2> playerWords{};
    uint8_t nativeMode=255;
    static constexpr std::array<uint8_t,6> maximum{7,3,4,4,2,1};
    static constexpr std::array<uint32_t,6> addresses{
        0xff8121,0xff8120,0xff8161,0xff815a,0xff8123,0xff8125};
    bool valid()const;
    void apply(cps2recomp::Machine&)const;
    void applyVersus(cps2recomp::Machine&)const;
    std::string encode()const;
    static GemFighterOptions decode(std::string_view);
    bool operator==(const GemFighterOptions&)const=default;
};

}
