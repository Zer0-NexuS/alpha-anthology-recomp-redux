#pragma once

#include <array>
#include <cstdint>
#include <span>

namespace alpha::alpha3_scene {

enum class Art { Arcade, Upper, Hyper };

template<uint32_t Base>
constexpr auto selectionHeading = [] {
    std::array<uint32_t,20> tiles{};
    for (unsigned i=0; i<tiles.size(); ++i) tiles[i]=Base+i;
    return tiles;
}();

template<uint32_t Base>
constexpr auto selectionTitle = [] {
    std::array<uint32_t,30> tiles{};
    for (unsigned i=0; i<10; ++i) tiles[i]=Base+i;
    for (unsigned i=11; i<tiles.size(); ++i) tiles[i]=Base+2+i;
    return tiles;
}();

template<Art Edition>
inline std::span<const uint32_t> ribbon(uint32_t tile,uint16_t attr,int y) {
    const unsigned palette=attr&31;
    constexpr auto &heading=Edition==Art::Arcade?selectionHeading<0x17280>:
        Edition==Art::Upper?selectionHeading<0x6a280>:selectionHeading<0x69680>;
    if ((palette==29&&y>=-16&&y<=12)||(Edition==Art::Hyper&&palette==30&&y>=196&&y<224)) {
        if (tile>=heading.front()&&tile<=heading.back())return heading;
    }
    if constexpr(Edition!=Art::Hyper){
        constexpr auto &title=Edition==Art::Arcade?selectionTitle<0x17253>:selectionTitle<0x6a253>;
        if (palette==30&&y>=196&&y<224&&tile>=title.front()&&tile<=title.back())return title;
    }
    return {};
}

inline int selectionShift(Art edition,uint32_t tile,unsigned palette,int x,int margin) {
    const uint32_t bank=edition==Art::Arcade?0x16c00:edition==Art::Upper?0x69c00:0x69000;
    // The grid cursor can flash using a portrait palette on these frames.
    if(tile>=bank+0x560&&tile<=bank+0x571)return 0;
    if (palette<8) return palette<4 ? -margin : margin;
    if (palette==8 || palette==9) return palette==8 ? -margin : margin;
    const bool name=(palette==27 || palette==28) && tile>=bank+0x4ce && tile<=bank+0x55f;
    const bool choice=palette==20 || palette==21 || palette==24 ||
        (palette==28 && tile>=bank+0xb1 && tile<=bank+0xd9)||
        (edition==Art::Hyper&&palette==31&&tile>=0x692c1&&tile<=0x692d5);
    if (palette==20 || palette==21)return palette==20?-margin:margin;
    return name||choice?(x<192?-margin:margin):0;
}

inline int mapShift(unsigned palette,int margin) {
    // MAX anchors the top portrait to the left and the opponent ladder to
    // the right. The globe, locator, and vertical ticker retain their phase.
    if(palette<=3)return -margin;
    if(palette>=10&&palette<=13)return margin;
    return 0;
}

template<uint32_t Base,unsigned Row>
constexpr auto mapTickerTiles=[] {
    std::array<uint32_t,32> tiles{};
    for(unsigned i=0;i<tiles.size();++i)tiles[i]=Base+Row*16+i+(i>=16?16:0);
    return tiles;
}();

template<uint32_t Base>
inline std::span<const uint32_t> mapTicker(uint32_t tile,uint16_t attr,int) {
    if((attr&31)!=15)return {};
    if((tile>=Base&&tile<=Base+0x0f)||(tile>=Base+0x20&&tile<=Base+0x2f))return mapTickerTiles<Base,0>;
    if((tile>=Base+0x10&&tile<=Base+0x1f)||(tile>=Base+0x30&&tile<=Base+0x3f))return mapTickerTiles<Base,1>;
    return {};
}

inline int profilePlateEdge(uint32_t tile,uint16_t attr,int x) {
    if ((attr&31)!=27) return 0;
    if ((tile==0x3cfd7 && x==32) || (tile==0x3f6d2 && x==48)) return -4;
    if ((tile==0x3cfd7 && x==336) || (tile==0x3f6d2 && x==320)) return 4;
    return 0;
}

inline bool profileSide(Art edition,uint32_t tile,unsigned palette) {
    const uint32_t column=edition==Art::Arcade?0x194a0:0x6c4a0;
    return palette==27 && (tile==0x3f6d1 || tile==0x3f6d3 || (tile>=column && tile<=column+0x23));
}

inline bool versusWipe(uint32_t tile,uint16_t attr) {
    return (attr&31)==30 && (tile==0x69c10 || tile==0x69c80 ||
        (tile>=0x71fc6 && tile<=0x71fcd) || tile==0x71fd1 ||
        (tile>=0x7225a && tile<=0x7226c) || (tile>=0x722d5 && tile<=0x722dc));
}

inline bool resultMatte(uint32_t tile,uint16_t attr) {
    return (attr&31)==28 && tile==0x12c3c;
}

template<Art Edition>
inline int gameOverEdge(uint32_t tile,uint16_t attr,int x) {
    constexpr uint32_t cells=Edition==Art::Arcade?0x19088:Edition==Art::Upper?0x6c088:0x6b488;
    if ((attr&31)!=30 || !(tile==0x3cd47 || tile==0x3dfe2 ||
        (tile>=cells && tile<=cells+0x33))) return 0;
    if (x==0) return -4;
    if (x==368) return 4;
    return 0;
}

template<uint32_t Base>
inline std::span<const uint32_t> announcementRibbon(uint32_t tile,uint16_t attr,int) {
    static constexpr std::array fight{Base+11,Base+12,Base+13};
    static constexpr std::array knockout{Base+26,Base+27,Base+28,Base+29,Base+30,Base+31};
    if((attr&31)!=30)return {};
    if(tile>=fight.front()&&tile<=fight.back())return fight;
    if(tile>=knockout.front()&&tile<=knockout.back())return knockout;
    return {};
}

inline int announcementBandEdge(uint32_t tile,uint16_t attr,int x) {
    if((attr&31)!=30)return 0;
    const bool blank=tile==0x12c04||tile==0x3e33f;
    if(x==0&&(blank||tile==0x3f40a))return -4;
    if(x==368&&(blank||tile==0x3f40e))return 4;
    return 0;
}

template<uint32_t Tile>
inline int mapLineEdge(uint32_t tile,uint16_t attr,int x) {
    // The crosshair line scrolls with the locator. Carry its unbroken
    // segments out to the wider canvas at the same one-pixel thickness.
    if((attr&31)!=17||tile!=Tile)return 0;
    if(x>=-16&&x<0)return -4;
    if(x>=368&&x<384)return 4;
    return 0;
}

} // namespace alpha::alpha3_scene
