#include "../src/scene_composition.h"
#include <sodium.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <tuple>

namespace {
using namespace cps2recomp;
using Assets = std::shared_ptr<const alpha::Assets>;
using Path = std::filesystem::path;

struct Fighter {
    unsigned id;
    const char* name;
    bool right;
    bool lower;
};

constexpr Fighter eagle{0x26, "Eagle", false, false};
constexpr Fighter maki{0x27, "Maki", true, false};
constexpr Fighter yun{0x2D, "Yun", false, true};
constexpr Fighter ingrid{0x2E, "Ingrid", true, true};
constexpr std::array fighters{eagle, maki, yun, ingrid};
constexpr std::array player{0xFF8400u, 0xFF8800u};
constexpr std::array comFlag{0xFF4311u, 0xFF4310u};
constexpr unsigned roster = 4;
constexpr unsigned fighterMode = 6;

struct Mode {
    const char* name;
    unsigned cursor;
    unsigned visibleRow;
    std::array<unsigned, 6> combatFlags;
};

constexpr std::array modes{
    Mode{"NORMAL",  0, 0, {0, 0, 0,   0,    0, 0}},
    Mode{"MAZI",    1, 1, {1, 0, 0,   0,    0, 0}},
    Mode{"SAIKYO",  2, 2, {0, 1, 0,   0,    0, 0}},
    Mode{"CLASSIC", 3, 3, {0, 0, 1, 255,    0, 255}},
    Mode{"S-RED",   4, 3, {0, 0, 0,   0, 0x80, 2}},
    Mode{"S-BLUE",  5, 1, {0, 0, 0, 255,    2, 3}},
    Mode{"S-GREEN", 6, 0, {0, 0, 0,   0, 0x82, 4}},
};
constexpr std::array modeFlagOffsets{0x15Bu, 0x130u, 0x15Fu, 0x133u, 0x123u, 0x122u};
constexpr unsigned visibleModes = 4;

void check(bool ok, std::string message) {
    if (!ok) throw std::runtime_error(message);
}

void writeFrame(const Path& file, std::span<const uint32_t> pixels, int width) {
    std::ofstream out(file, std::ios::binary);
    out << "P6\n" << width << ' ' << alpha::sourceHeight << "\n255\n";
    for (auto pixel : pixels) {
        const char rgb[]{char(pixel), char(pixel >> 8), char(pixel >> 16)};
        out.write(rgb, sizeof(rgb));
    }
    check(bool(out), "Capture failed: " + file.string());
}

struct Match {
    alpha::NativeGame game;
    alpha::WideScene scene;
    bool wide;

    explicit Match(Assets assets, bool wide) : game(std::move(assets)), wide(wide) {
        game.wideGameplay(wide);
        board().drawing = false;
    }
    Machine& board() { return game.machine(); }
    unsigned step(unsigned side) { return board().Read8(player[side] + 5); }
    unsigned cursor(unsigned side) { return board().Read8(player[side] + 0x5C); }
    unsigned fighter(unsigned side) { return board().Read8(player[side] + 0x117); }
    unsigned position(unsigned side) { return board().Read16(player[side] + 0x12); }
    bool screen(unsigned phase, unsigned kind) {
        return board().Read16(0xFF8000) == 2 && board().Read16(0xFF8004) == kind &&
               board().Read16(0xFF8008) == phase;
    }
    void fields(unsigned count, rhk::net::Pads pads = {}) {
        while (count--) game.step(pads);
    }
    void press(rhk::net::Pads pads, unsigned wait = 12) {
        fields(4, pads);
        fields(wait);
    }
    void start(std::array<uint8_t, 2> control = {}) {
        auto options = game.hyperOptions();
        options.versus = control;
        game.hyperOptions(options);
        fields(90);
        press({kStart, 0}, 116);
        press({kPunch1, 0}, 106);
        check(screen(roster, 2) && step(0) == 0 && step(1) == 0, "Versus roster failed to open");
        for (unsigned side = 0; side < 2; ++side)
            check(board().Read8(comFlag[side]) == control[side], "Human/COM option differs");
    }
    void point(std::array<const Fighter*, 2> picks) {
        rhk::net::Pads vertical{}, horizontal{};
        for (unsigned side = 0; side < 2; ++side) {
            if (const auto* pick = picks[side]) {
                (side ? vertical.p2 : vertical.p1) = pick->lower ? kDown : kUp;
                (side ? horizontal.p2 : horizontal.p1) = pick->right ? kRight : kLeft;
                if (pick->right == bool(side)) (side ? horizontal.p2 : horizontal.p1) = 0;
            }
        }
        for (unsigned i = 0; i < 2; ++i) press(vertical);
        for (unsigned i = 0; i < 6; ++i) press(horizontal);
        for (unsigned side = 0; side < 2; ++side)
            if (picks[side]) check(fighter(side) == picks[side]->id, "Unexpected roster cursor destination");
    }
    void capture(const Path& path, rhk::net::Pads pads = {}) {
        board().drawing = true;
        scene.step(game, pads);
        if (wide) writeFrame(path, scene.picture().pixels, alpha::wideWidth);
        else writeFrame(path, alpha::ReadAuthenticFrame(game, &scene), alpha::sourceWidth);
        board().drawing = false;
    }
    void chooseMode(unsigned side, const Mode& mode) {
        check(step(side) == fighterMode && cursor(side) == 0, "Expected NORMAL at mode entry");
        auto send = [&](unsigned button) {
            press(side == 0 ? rhk::net::Pads{button, 0} : rhk::net::Pads{0, button});
        };
        if (mode.visibleRow == 3) send(kUp);
        else for (unsigned i = 0; i < mode.visibleRow; ++i) send(kDown);
        if (mode.cursor >= visibleModes) send(kStart | kRight);
        check(cursor(side) == mode.cursor,
              std::string("Mode cursor did not reach ") + mode.name + " on P" + std::to_string(side + 1));
    }
    void verifyCombatMode(unsigned side, const Mode& mode) {
        for (unsigned i = 0; i < modeFlagOffsets.size(); ++i) {
            const auto actual = board().Read8(player[side] + modeFlagOffsets[i]);
            if (actual != mode.combatFlags[i])
                throw std::runtime_error(std::string("Live round did not keep ") + mode.name + " on P" +
                    std::to_string(side + 1) + ", flag " + std::to_string(modeFlagOffsets[i]) +
                    " expected " + std::to_string(mode.combatFlags[i]) + ", found " + std::to_string(actual));
        }
    }
    void battle(std::array<unsigned, 2> expected, rhk::net::Pads confirm, const Path& path) {
        for (unsigned i = 0; i < 20 && !screen(6, 4); ++i) press(confirm, 38);
        check(screen(6, 4), "Confirmation did not reach the live match");
        for (unsigned i = 0; i < 480 && board().Read16(0xFF800C) < 4; ++i) fields(1);
        check(board().Read16(0xFF800C) == 4, "The round intro did not reach playable combat");
        // Allow the round banner and the start-of-round input lock to clear.
        fields(270);
        const std::array startX{position(0), position(1)};
        unsigned movement = 0;
        const rhk::net::Pads walk{confirm.p1 ? unsigned(kRight) : 0, confirm.p2 ? unsigned(kLeft) : 0};
        for (unsigned i = 0; i < 180; ++i) {
            fields(1, i >= 60 && i < 135 ? walk : rhk::net::Pads{});
            for (unsigned side = 0; side < 2; ++side)
                if (position(side) != startX[side]) movement |= 1u << side;
        }
        check(screen(6, 4) && fighter(0) == expected[0] && fighter(1) == expected[1],
              "Live combat roster differs from the selected fighters");
        capture(path);
        check(movement == 3 && !board().cpu.interpreted,
              "Movement mask " + std::to_string(movement) + ", interprets " +
              std::to_string(board().cpu.interpreted) + ", initial X " +
              std::to_string(startX[0]) + "/" + std::to_string(startX[1]) +
              ", round phase " + std::to_string(board().Read16(0xFF800C)) +
              "/" + std::to_string(board().Read16(0xFF8010)));
    }
};

void auditIngridPortraits(const Assets& assets, bool wide, const Path& out) {
    Match match(assets, wide);
    match.start();
    for(unsigned i=0;i<2;++i)match.press({kDown,kDown});
    for(unsigned i=0;i<5;++i)match.press({kRight,0});
    match.press({kRight,0},5);
    check(match.fighter(0)==ingrid.id&&match.fighter(1)==ingrid.id,"Ingrid mirror selector did not open");
    match.capture(out/(wide?"ingrid-select-wide.ppm":"ingrid-select-4x3.ppm"));
    const auto select=wide?match.scene.picture().pixels:alpha::ReadAuthenticFrame(match.game,&match.scene);
    const int width=wide?alpha::wideWidth:alpha::sourceWidth;
    const int rightPreview=343+(wide?2*alpha::wideSide:0);
    check((select[116*width+44]&0xffffffu)==0x0099dd,"P1 Ingrid preview lost the gold hair ornament");
    check((select[130*width+rightPreview]&0xffffffu)==0x3355aa,"P2 Ingrid preview lost the face shading");
    if(!wide)return;

    const rhk::net::Pads confirm{kPunch1,kPunch1};
    match.fields(136);
    match.press(confirm,90);
    match.press(confirm,90);
    match.press(confirm,930);
    match.press(confirm,561);
    // Walk both fighters to each boundary so the jump passes the HUD
    // portrait band with the camera clamped at the edge of the stage.
    match.fields(255,{kLeft,kLeft});
    match.fields(20);
    match.fields(6,{kUp,0});
    match.fields(6);
    check(match.screen(6,4)&&match.fighter(0)==ingrid.id&&match.fighter(1)==ingrid.id,
          "Ingrid mirror did not reach playable combat");
    match.capture(out/"ingrid-battle-left.ppm");
    check((match.scene.picture().pixels[42*width+21]&0xffffffu)==0x88aaff,
          "Ingrid's face entered the HUD layer at the left boundary");

    match.fields(7);
    match.press({kPunch3,0},26);
    match.fields(5,{kUp|kLeft,0});
    match.fields(15);
    match.fields(5,{kKick1,0});
    match.fields(75);
    match.fields(460,{kRight,kRight});
    match.fields(10);
    match.fields(5,{0,kUp});
    match.fields(10);
    match.fields(1,{0,kPunch3});
    match.capture(out/"ingrid-battle-right.ppm",{0,kPunch3});
    const auto& rightPicture=match.scene.picture().pixels;
    // The widened bar moves the name over the jumping fighter. Check the
    // name ink and the visible fighter pixels below it at the edge.
    check((rightPicture[29*width+488]&0xffffffu)==0xffffddu &&
          (rightPicture[43*width+488]&0xffffffu)==0x88aaffu,
          "Ingrid's name and jumping fighter lost their right-edge draw order");
    check(!match.board().cpu.interpreted,"Ingrid mirror left the native translation");
}

void auditVersusWipes(const Path& data, const Path& out) {
    const auto logoInk=[](uint32_t pixel){
        return (pixel&255)>=180&&((pixel>>8)&255)>=180&&((pixel>>16)&255)<44;
    };
    const auto greenMatte=[](uint32_t pixel){
        return (pixel&255)<20&&((pixel>>8)&255)>180&&((pixel>>16)&255)<24;
    };
    for(const std::string name:{"alpha3","upper","hyper","hyper-max"}){
        Match match(std::make_shared<alpha::Assets>(data/name),true);
        unsigned swept=0;
        bool capturedMatte=false,capturedLogo=false;
        for(unsigned field=0;field<1010;++field){
            unsigned button=0;
            if((field>=90&&field<94)||(field>=180&&field<184))button=kStart;
            if(field>=300&&(field-300)%120<4)button=kPunch1;
            const rhk::net::Pads pads{button,button};
            const unsigned part=match.board().Read16(0xff800c);
            if(!match.screen(4,4)||part<2||field%2){match.fields(1,pads);continue;}
            match.board().drawing=true;
            match.scene.step(match.game,pads);
            match.board().drawing=false;
            const auto& pixels=match.scene.picture().pixels;
            unsigned count=0;
            int left=alpha::wideWidth,right=-1,top=alpha::sourceHeight,bottom=-1;
            bool bothEdges=false;
            for(int y=0;y<alpha::sourceHeight;++y){
                const auto* row=pixels.data()+y*alpha::wideWidth;
                bothEdges|=greenMatte(row[0])&&greenMatte(row[alpha::wideWidth-1]);
                for(int x=0;x<alpha::wideWidth;++x){
                    if(!logoInk(row[x]))continue;
                    ++count;
                    left=std::min(left,x);right=std::max(right,x);
                    top=std::min(top,y);bottom=std::max(bottom,y);
                }
            }
            if(part==2){
                ++swept;
                check(!count||(left>=alpha::wideSide&&right<alpha::wideWidth-alpha::wideSide),
                      name+" showed parked transition letters in the widescreen margins");
                if(bothEdges&&!capturedMatte){
                    writeFrame(out/(name+"-wipe.ppm"),pixels,alpha::wideWidth);
                    capturedMatte=true;
                }
            }
            // MAX's settled outline occupies this native 512x224 footprint.
            if(part==4&&!capturedLogo&&count==5527&&left==67&&right==443&&top==56&&bottom==180){
                writeFrame(out/(name+"-logo.ppm"),pixels,alpha::wideWidth);
                capturedLogo=true;
            }
        }
        check(swept>=20&&capturedMatte&&capturedLogo,name+" did not reproduce the MAX wipe and settled logo");
        check(match.screen(6,4)&&!match.board().cpu.interpreted,name+" did not reach native battle after the wipe");
        std::cout<<"VERSUS_WIPE "<<name<<" pass fields="<<swept<<'\n';
    }
}

using Raster = std::array<uint32_t,alpha::sourceWidth*alpha::sourceHeight>;

// Render the unextended object list directly. Each reference pass selects
// the original palette group independently of the widescreen placement.
void referenceObjects(Video& video,int y,Raster& result,bool (*group)(uint32_t,uint16_t),
                      bool completeHud=false) {
    const auto wide=video.wide;
    const auto mask=video.layerMask,markedLayers=video.markLayers;
    const bool marks=video.markObjects;
    const auto predicate=video.panelObject;
    auto place=std::move(video.placeObject);
    video.wide={};
    video.layerMask=1;
    video.markLayers=0;
    video.markObjects=true;
    video.panelObject=group;
    video.placeObject=[group,completeHud](uint32_t tile,uint16_t attr,int&,int&){
        if(!completeHud)return group(tile,attr);
        const unsigned palette=attr&31u;
        return (tile<0xa8000u||tile>=0xbbe00u)&&((palette>=21u&&palette<=24u)||palette>=26u);
    };
    video.RenderLine(y,result.data()+y*alpha::sourceWidth);
    video.placeObject=std::move(place);
    video.panelObject=predicate;
    video.markObjects=marks;
    video.markLayers=markedLayers;
    video.layerMask=mask;
    video.wide=wide;
}

void auditAnnouncementSprites(const Path& data,const Path& out) {
    std::ifstream script("tests/hyper_result_versus_inputs.txt");
    check(bool(script),"Missing original-controller ROUND/KO replay");
    std::map<unsigned,rhk::net::Pads> input;
    std::string text;
    while(std::getline(script,text)){
        std::istringstream row(text);
        unsigned field;
        rhk::net::Pads pads{};
        if(row>>field>>std::hex>>pads.p1>>pads.p2)input[field]=pads;
    }
    constexpr std::array fields{1025u,1200u,2660u};
    constexpr std::array phase{4u,6u,8u};
    constexpr std::array names{"round","meters","knockout"};
    for(const std::string edition:{"hyper","hyper-max"}){
        Match match(std::make_shared<alpha::Assets>(data/edition),true);
        rhk::net::Pads pads{};
        unsigned sample=0;
        for(unsigned field=0;field<=fields.back();++field){
            if(const auto at=input.find(field);at!=input.end())pads=at->second;
            if(field!=fields[sample]){match.fields(1,pads);continue;}
            check(match.screen(6,4)&&match.board().Read16(0xff800c)==phase[sample],edition+" missed the expected live round phase");
            const bool meters=sample==1;
            Raster native{};
            match.board().drawing=true;
            match.scene.step(match.game,pads,[&](int y){
                if(y<200)return;
                referenceObjects(match.board().video,y,native,meters?
                    +[](uint32_t,uint16_t attr){return (attr&31)>=27&&(attr&31)<=28;}:
                    +[](uint32_t,uint16_t attr){return (attr&31)==30;});
            });
            match.board().drawing=false;
            const auto& hud=match.scene.hudPixels();
            const auto& image=match.scene.picture().pixels;
            unsigned compared=0,shaded=0;
            for(int y=200;y<alpha::sourceHeight;++y){
                for(int x=0;x<alpha::sourceWidth;++x){
                    const uint32_t expected=native[y*alpha::sourceWidth+x];
                    if(!(expected&0x40000000u))continue;
                    const int project=meters?(x<192?x:x+128):x+64;
                    const int at=y*alpha::wideWidth+project;
                    check((hud[at]&0x5f000000u)==(expected&0x5f000000u)&&
                          image[at]==(hud[at]&0xffffffu),edition+" displaced the "+names[sample]+" tiles");
                    if(image[at]!=(expected&0xffffffu)){
                        check(meters&&edition=="hyper-max"&&y>=208&&y<=219,
                              edition+" recoloured pixels outside the meter fill");
                        ++shaded;
                    }
                    ++compared;
                }
            }
            check(compared>=64,edition+" produced too little bottom-edge sprite evidence");
            writeFrame(out/(edition+"-"+names[sample]+".ppm"),image,alpha::wideWidth);
            std::cout<<"ALPHA3_SPRITE_GEOMETRY "<<edition<<' '<<names[sample]<<" pass pixels="<<compared
                     <<" shaded="<<shaded<<std::endl;
            ++sample;
        }
        check(sample==fields.size()&&!match.board().cpu.interpreted&&!match.board().soundCpu.interpreted,
              edition+" did not complete the native ROUND and KO test");
    }
}

void auditMapSprites(const Path& data,const Path& out) {
    for(const std::string edition:{"alpha3","upper"}){
        Match match(std::make_shared<alpha::Assets>(data/edition),true);
        const unsigned mapField=edition=="alpha3"?984:1008;
        for(unsigned field=0;field<mapField;++field){
            const unsigned buttons=field>=360&&field<363?kStart:
                (field>=430&&field<433)||(field>=550&&(field-550)%40<4)?kPunch1:0;
            match.fields(1,{buttons,0});
        }
        check(match.screen(2,4)&&match.board().Read16(0xff800c)==2,edition+" did not reach the real Arcade map");
        Raster native{};
        match.board().drawing=true;
        match.scene.step(match.game,{},[&](int y){
            if(y>=20&&y<39)referenceObjects(match.board().video,y,native,
                [](uint32_t,uint16_t attr){return (attr&31)<4;});
            if(y>=70&&y<150)referenceObjects(match.board().video,y,native,
                [](uint32_t,uint16_t attr){return (attr&31)>=10&&(attr&31)<=13;});
        });
        const auto& image=match.scene.picture().pixels;
        const auto verify=[&](int left,int right,int top,int bottom,int offset){
            unsigned pixels=0;
            for(int y=top;y<bottom;++y)for(int x=left;x<right;++x){
                const uint32_t expected=native[y*alpha::sourceWidth+x];
                if(!(expected&0x40000000u))continue;
                check(image[y*alpha::wideWidth+x+offset]==(expected&0xffffffu),
                      edition+" Arcade map sprite disagrees with the MAX edge placement");
                ++pixels;
            }
            check(pixels>=256,edition+" Arcade map sprite was too small to verify");
            return pixels;
        };
        const unsigned portrait=verify(8,95,20,39,0);
        const unsigned ladder=verify(310,350,70,150,128);
        writeFrame(out/(edition+"-map.ppm"),image,alpha::wideWidth);
        check(!match.board().cpu.interpreted,edition+" map was not a native replay");
        std::cout<<"ALPHA3_MAP_GEOMETRY "<<edition<<" pass portrait="<<portrait<<" ladder="<<ladder<<'\n';
    }
}

void auditHumans(const Assets& assets, bool wide, const Fighter& first, const Fighter& second, const Path& out) {
    const auto label = std::string(first.name) + "-" + second.name + (wide ? "-wide" : "-4x3");
    Match match(assets, wide);
    match.start();
    match.point({&first, &second});
    match.press({kPunch1, kPunch1}, 30);
    check(match.screen(roster, 2) && match.step(0) == fighterMode && match.step(1) == fighterMode,
          label + ": both fighters must skip the version choices");
    match.fields(44);
    match.capture(out / (label + "-mode.ppm"));
    match.press({kPunch1, kPunch1}, 55);
    check(match.step(0) == 8 && match.step(1) == 8, label + ": both ISM choices must be available");
    match.capture(out / (label + "-style.ppm"));
    match.battle({first.id, second.id}, {kPunch1, kPunch1}, out / (label + "-battle.ppm"));
    std::cout << "HUMAN " << label << " style=pass battle=pass movement=both\n" << std::flush;
}

void auditModes(const Assets& assets, bool wide, bool hidden, const Path& out) {
    const auto display = wide ? "wide" : "4x3";
    for (const auto& [first, second] : {std::pair{yun, eagle}, std::pair{eagle, yun},
                                       std::pair{maki, ingrid}, std::pair{ingrid, maki}}) {
        const unsigned from = hidden ? visibleModes : 0;
        const unsigned to = hidden ? modes.size() : visibleModes;
        for (unsigned i = from; i < to; ++i) {
            const auto& p1 = modes[i];
            const auto& p2 = modes[i + 1 < to ? i + 1 : from];
            const auto label = std::string(first.name) + "-" + p1.name + "_" + second.name +
                              "-" + p2.name + "_" + display;
            Match match(assets, wide);
            match.start();
            match.point({&first, &second});
            match.press({kPunch1, kPunch1}, 74);
            match.chooseMode(0, p1);
            match.chooseMode(1, p2);
            check(match.cursor(0) == p1.cursor, "P2 input changed the P1 mode");
            match.capture(out / (label + "-mode.ppm"));
            match.battle({first.id, second.id}, {kPunch1, kPunch1}, out / (label + "-battle.ppm"));
            match.press({kPunch1, kKick1}, 26);
            match.press({kKick2, kPunch2}, 26);
            match.verifyCombatMode(0, p1);
            match.verifyCombatMode(1, p2);
            check(match.screen(6, 4) && !match.board().cpu.interpreted, "Mode combat left native execution");
            std::cout << "HUMAN_MODES " << display << ' ' << first.name << ' ' << p1.name << ' '
                      << second.name << ' ' << p2.name << " pass\n" << std::flush;
        }
    }
}

void auditComputer(const Assets& assets, unsigned cpu, const Path& out) {
    const unsigned human = 1 - cpu;
    std::array<uint8_t, 2> options{};
    options[cpu] = 1;
    Match match(assets, true);
    match.start(options);
    std::array<const Fighter*, 2> picks{};
    picks[human] = human ? &maki : &yun;
    match.point(picks);
    const rhk::net::Pads confirm{human == 0 ? unsigned(kPunch1) : 0, human == 1 ? unsigned(kPunch1) : 0};
    std::set<unsigned> verified;
    // Vary when the human confirms and keep the original random draw.
    for (unsigned delay = 0; delay < 480 && verified.size() < fighters.size(); ++delay) {
        check(match.step(cpu) == 0, "COM selected a fighter before the human");
        const auto idle = match.game.save();
        match.press(confirm, 30);
        check(match.step(human) == fighterMode, "Human reached selection step " +
              std::to_string(match.step(human)) + " in COM Versus at delay " + std::to_string(delay));
        for (const auto& selected : fighters) {
            if (match.fighter(cpu) != selected.id || !verified.insert(selected.id).second) continue;
            const auto label = "COM-P" + std::to_string(cpu + 1) + "-" + selected.name;
            const auto& mode = modes[verified.size() % visibleModes];
            match.fields(44);
            match.chooseMode(human, mode);
            std::array<unsigned, 2> expected{};
            expected[cpu] = selected.id;
            expected[human] = picks[human]->id;
            match.battle(expected, confirm, out / (label + "-battle.ppm"));
            match.verifyCombatMode(human, mode);
            std::cout << "COM_MODES " << cpu + 1 << ' ' << selected.name << ' ' << picks[human]->name
                      << ' ' << mode.name << " pass delay=" << delay << '\n' << std::flush;
        }
        match.game.load(idle);
        match.board().drawing = false;
        match.fields(1);
    }
    check(verified.size() == fighters.size(), "Random COM audit did not draw every imported fighter");
}

void auditBattleTransitions(const Assets& assets, const Path& out) {
    // These two real CPU draws used to exit while the round intro loaded.
    constexpr std::array opponents{0x0Du, 0x19u};
    constexpr std::array delays{0u, 56u};
    for (bool wide : {false, true}) {
        for (const auto& human : fighters) {
            for (unsigned draw = 0; draw < opponents.size(); ++draw) {
                Match match(assets, wide);
                match.start({0, 1});
                match.point({&human, nullptr});
                match.fields(delays[draw]);
                match.press({kPunch1, 0}, 74);
                check(match.fighter(1) == opponents[draw], "Unexpected COM opponent for stage regression");
                const auto label = std::string(human.name) + "-COM-" + std::to_string(opponents[draw]) +
                                   (wide ? "-wide" : "-4x3");
                match.battle({human.id, opponents[draw]}, {kPunch1, 0}, out / (label + ".ppm"));
                check(match.board().Read16(0xFF8100) == 2 * opponents[draw], "Wrong round intro stage");
                std::cout << "BATTLE_STAGE " << label << " playable=1 interpreted=0\n" << std::flush;
            }
        }
    }
}

void auditVegaStageEffects(const Assets& assets, bool wide, const Path& out) {
    constexpr unsigned vega = 0x1C;
    Match match(assets, wide);
    match.start({0, 1});
    match.point({&eagle, nullptr});
    for (unsigned delay = 0; delay < 480; ++delay) {
        check(match.step(1) == 0, "COM selected a fighter before the human");
        const auto idle = match.game.save();
        match.press({kPunch1, 0}, 74);
        if (match.fighter(1) == vega) {
            const auto label = wide ? "vega-effects-wide" : "vega-effects-4x3";
            match.battle({eagle.id, vega}, {kPunch1, 0}, out / (std::string(label) + ".ppm"));
            check(match.board().Read16(0xFF8100) == vega * 2, "Wrong stage for the Vega effects check");
            match.fields(180, {kLeft, 0});
            match.fields(180, {kRight, 0});
            check(match.board().cpu.interpreted == 0, "Vega effects left the native translation");
            std::cout << "STAGE_EFFECTS " << label << " pass\n";
            return;
        }
        match.game.load(idle);
        match.board().drawing = false;
        match.fields(1);
    }
    throw std::runtime_error("The Vega stage effects replay did not draw the required opponent");
}

void auditPowerMeterFrame(Match& match,const Path& path,bool wide,unsigned charge,int firstFillRow){
    for(unsigned i=0;i<5;++i){
        match.board().Write16(0xff851e,charge);
        match.board().Write16(0xff891e,charge);
        match.fields(1);
    }
    Raster reference{};
    match.board().drawing=true;
    match.scene.step(match.game,{},[&](int y){
        if(wide&&y>=200)referenceObjects(match.board().video,y,reference,
            +[](uint32_t,uint16_t attr){return (attr&31u)==27u||(attr&31u)==28u;},true);
    });
    const auto& wideFrame=match.scene.picture().pixels;
    std::array<unsigned,2> shaded{};
    unsigned preserved=0;
    if(wide){
        std::array<std::set<int>,2> rows;
        for(int y=200;y<224;++y)for(int x=0;x<384;++x){
            const uint32_t native=reference[y*384+x];
            if(!(native&0x40000000u))continue;
            const unsigned side=x>=192;
            const uint32_t actual=wideFrame[y*512+x+side*128];
            if((native&0xffffffu)==(actual&0xffffffu)){++preserved;continue;}
            check(charge&&y>=firstFillRow&&y<220,"Pixel changed outside the widescreen fill at "+
                  std::to_string(x)+","+std::to_string(y));
            ++shaded[side];
            rows[side].insert(y);
        }
        check(preserved>=512,"Meter frame or lettering coverage was lost");
        if(charge)check(shaded[0]>=40&&shaded[1]>=40&&rows[0].size()>=3&&rows[1].size()>=3,
                        "Both meters must show a gradient across multiple rows");
        writeFrame(path,wideFrame,512);
    }else{
        const auto authentic=alpha::ReadAuthenticFrame(match.game,&match.scene);
        const auto original=alpha::ReadAuthenticFrame(match.game);
        constexpr auto lower=200*alpha::sourceWidth;
        check(std::equal(authentic.begin()+lower,authentic.end(),original.begin()+lower),
              "The authentic HYPER MAX power meters were tinted");
        preserved=authentic.size();
        writeFrame(path,authentic,384);
    }
    std::cout<<"POWER_METER "<<path.stem().string()<<" p1="<<shaded[0]<<" p2="<<shaded[1]
             <<" preserved="<<preserved<<'\n';
    match.board().drawing=false;
}

void auditLegacyVersus(const Assets& assets, const Path& out) {
    constexpr std::array fighterIds{69u, 70u, 71u, 81u, 53u, 54u, 55u, 57u};
    std::ifstream recordings("tests/hyper_max_legacy_versions.txt");
    check(bool(recordings), "Missing HYPER MAX legacy controller recordings");
    for (const unsigned id : fighterIds) {
        unsigned fighter, stage, eventCount;
        check(bool(recordings >> fighter >> stage >> eventCount) && fighter == id &&
              stage == unsigned(id >= 64) && eventCount > 0, "Invalid legacy recording header");
        std::vector<std::pair<unsigned, rhk::net::Pads>> events;
        for (unsigned i = 0; i < eventCount; ++i) {
            unsigned field;
            rhk::net::Pads pads{};
            check(bool(recordings >> field >> std::hex >> pads.p1 >> pads.p2 >> std::dec) &&
                  (events.empty() || field > events.back().first), "Invalid legacy controller event");
            events.emplace_back(field, pads);
        }
        for (bool wide : {false, true}) {
            Match match(assets, wide);
            rhk::net::Pads held{};
            unsigned frame = 0;
            for (const auto& [at, pads] : events) {
                match.fields(at - frame, held);
                frame = at;
                held = pads;
            }
            check(held.p1 == 0 && held.p2 == 0, "Legacy replay left a button held");
            match.fields(700);
            const unsigned part = match.board().Read16(0xff800c);
            const unsigned actualStage = match.board().Read16(0xff8100) / 2;
            check(match.screen(6, 4) && part >= 4 && actualStage == stage,
                  "Legacy Versus did not reach a playable match for fighter " + std::to_string(id) +
                  ", round step " + std::to_string(part) + ", stage " + std::to_string(actualStage));
            const std::array initial{match.position(0), match.position(1)};
            match.fields(45, {kRight, kLeft});
            check(match.position(0) != initial[0] && match.position(1) != initial[1],
                  "Legacy Versus fighters could not move");
            check(match.board().Read8(0xff8503) == fighter && match.board().Read8(0xff8903) == fighter &&
                  !match.board().cpu.interpreted, "Legacy Versus changed the selected fighter versions");
            const auto label = std::to_string(id) + (wide ? "-wide" : "-4x3");
            match.capture(out / ("legacy-" + label + ".ppm"));
            auditPowerMeterFrame(match,out/("legacy-meter-"+label+".ppm"),wide,72u,id>=64u?211:208);
            std::cout << "LEGACY_VERSUS " << label << " stage=" << stage << " pass\n";
        }
    }
}

void auditPowerMeterGradients(const Assets& assets,const Path& out) {
    constexpr rhk::net::Pads confirm{kPunch1,kPunch1};
    for(const auto [name,direction,ism]:std::array{
            std::tuple{"a-ism",0u,0u},std::tuple{"x-ism",unsigned(kUp),255u},
            std::tuple{"v-ism",unsigned(kDown),1u}}){
        Match match(assets,true);
        match.start();
        match.point({&yun,&eagle});
        match.press(confirm,74);
        match.press(confirm,74);
        check(match.step(0)==8&&match.step(1)==8,"The actual ISM selection did not open");
        if(direction)match.press({direction,direction},32);
        match.battle({yun.id,eagle.id},confirm,out/(std::string(name)+"-live.ppm"));
        check(match.board().Read8(0xff8533)==ism&&match.board().Read8(0xff8933)==ism,
              "The selected ISM did not reach both fighters");
        const auto battle=match.game.save();
        for(bool wide:{false,true}){
            for(unsigned charge:{0u,24u,72u,144u}){
                match.game.load(battle);
                match.game.wideGameplay(wide);
                const auto label=std::string(name)+"-charge-"+std::to_string(charge)+(wide?"-wide":"-4x3");
                auditPowerMeterFrame(match,out/(label+".ppm"),wide,charge,211);
            }
        }
    }
}

void auditLifeBarFrame(Match& match,const Path& path,bool wide,bool damaged){
    match.board().drawing=true;
    match.scene.step(match.game,{});
    const auto raw=alpha::ReadAuthenticFrame(match.game);
    const auto authentic=alpha::ReadAuthenticFrame(match.game,&match.scene);
    const auto& picture=wide?match.scene.picture().pixels:authentic;
    const int width=wide?alpha::wideWidth:alpha::sourceWidth;
    unsigned comparisons=0;
    for(int y=18;y<24;++y){
        for(bool right:{false,true}){
            const int nativeStart=right?208:32,nativeEnd=right?352:176;
            const auto original=[&](int x){return (raw[y*384+x]&0xffffffu)==0x00eeffu;};
            int start=nativeStart,end=nativeEnd;
            while(start<end&&!original(start))++start;
            while(end>start&&!original(end-1))--end;
            check(end>start,"Missing original life fill");
            check(damaged?(end-start<144):(end-start==144),"Unexpected native life fill length");
            if(wide){
                start=alpha::hyper_max_hud::wideBoundary(start);
                end=alpha::hyper_max_hud::wideBoundary(end);
                if(!damaged)check(end-start==208,"Full 16:9 life bar does not span 208 pixels");
            }
            for(int x=start;x<end;++x){
                const auto ink=alpha::hyper_max_hud::fillColour(right?end-1-x:x-start,end-start,right);
                check((picture[y*width+x]&0xffffffu)==ink,"MAX life gradient has the wrong color or position");
                ++comparisons;
            }
            check((picture[y*width+(right?end-1:start)]&0xffffffu)==(right?0xefd600u:0x00f700u),
                  "The outside life colors must match PSP MAX");
            check((picture[y*width+(right?start:end-1)]&0xffffffu)==0x00e7efu,
                  "The inside life colors must match PSP MAX");
        }
    }
    if(!wide){
        for(unsigned i=0;i<raw.size();++i){
            if(i/384>=18&&i/384<24&&(raw[i]&0xffffffu)==0x00eeffu)continue;
            check(raw[i]==authentic[i],"An original 4:3 pixel outside the life fills changed");
        }
    }
    check(!match.board().cpu.interpreted,"HYPER MAX health replay interpreted code");
    writeFrame(path,picture,width);
    match.board().drawing=false;
    std::cout<<"LIFE_BAR "<<path.stem().string()<<" fill_pixels="<<comparisons<<" native_width="<<width<<'\n';
}

void auditLifeBars(const Assets& assets,const Path& out){
    constexpr rhk::net::Pads confirm{kPunch1,kPunch1};
    for(bool wide:{false,true}){
        Match match(assets,wide);
        match.start();
        match.point({&yun,&eagle});
        match.press(confirm,74);
        match.press(confirm,74);
        const std::string mode=wide?"wide":"4x3";
        match.battle({yun.id,eagle.id},confirm,out/(mode+"-battle.ppm"));
        auditLifeBarFrame(match,out/(mode+"-full.ppm"),wide,false);

        // Normal controller input moves the fighters into range, then deals
        // damage to each side while the game draws its live damage strips.
        match.fields(53,{kRight,kLeft});
        for(unsigned i=0;i<7;++i)match.press({kPunch3,0},27);
        match.fields(45,{kRight,kLeft});
        for(unsigned i=0;i<7;++i)match.press({0,kPunch3},27);
        auditLifeBarFrame(match,out/(mode+"-damaged.ppm"),wide,true);
    }
}
}

int main(int argc, char** argv) try {
    if (argc != 4 || sodium_init() < 0) return 2;
    const Path output = argv[2];
    std::filesystem::create_directories(output);
    const std::string_view suite = argv[3];
    if(suite=="alpha3-versus-wipes"){
        auditVersusWipes(argv[1],output);
        std::cout<<"HYPER_MAX_SUITE "<<suite<<" pass\n";
        return 0;
    }
    if(suite=="alpha3-maps"||suite=="hyper-announcements"){
        if(suite=="alpha3-maps")auditMapSprites(argv[1],output);
        else auditAnnouncementSprites(argv[1],output);
        std::cout<<"HYPER_MAX_SUITE "<<suite<<" pass\n";
        return 0;
    }
    const auto assets = std::make_shared<alpha::Assets>(argv[1]);
    check(assets->hyperMax, "Expected the HYPER MAX data directory");
    if (suite == "wide" || suite == "4x3") {
        const bool wide = suite == "wide";
        auditHumans(assets, wide, yun, eagle, output);
        auditHumans(assets, wide, eagle, yun, output);
        auditHumans(assets, wide, maki, ingrid, output);
        auditHumans(assets, wide, ingrid, maki, output);
    } else if (suite == "modes-wide" || suite == "modes-4x3" || suite == "hidden-wide") {
        auditModes(assets, suite != "modes-4x3", suite == "hidden-wide", output);
    } else if (suite == "com-p1" || suite == "com-p2") {
        auditComputer(assets, suite == "com-p1" ? 0 : 1, output);
    } else if (suite == "battle-stages") {
        auditBattleTransitions(assets, output);
    } else if (suite == "stage-effects") {
        auditVegaStageEffects(assets, false, output);
        auditVegaStageEffects(assets, true, output);
    } else if (suite == "legacy-versions") {
        auditLegacyVersus(assets, output);
    } else if (suite == "ingrid-portraits") {
        auditIngridPortraits(assets, false, output);
        auditIngridPortraits(assets, true, output);
    } else if (suite == "power-meter-gradients") {
        auditPowerMeterGradients(assets,output);
    } else if (suite == "life-bar-gradients") {
        auditLifeBars(assets,output);
    } else {
        throw std::runtime_error("Unknown HYPER MAX selection audit");
    }
    std::cout << "HYPER_MAX_SUITE " << suite << " pass\n";
    return 0;
} catch (const std::exception& problem) {
    std::cerr << problem.what() << '\n';
    return 1;
}
