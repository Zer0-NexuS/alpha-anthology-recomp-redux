// Execute the real recovered routines and input-driven fights, with native AOT.
#include "../src/native_game.h"
#include "../src/scene_composition.h"
#include "../src/state_with_frame.h"
#include <sodium.h>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <sstream>
#include <map>
#include <cstdlib>

using NativeHook=bool(*)(cps2recomp::M68K&,uint32_t);
thread_local NativeHook originalHook=nullptr;
thread_local unsigned heldPairCalls=0;
uint32_t cameraEntry=0x25FC2,cameraHeld=0xFF2F85,keepEntry=0x48040,pairEntry=0x480EE,pairLeft=0x48120,pairRight=0x4813E;
uint32_t halfOffset=0xA6,edgeOffset=0xAD,computerOffset=0x124,roundStep=6,projectileStride=0x100,projectileCount=12;
bool goldCamera=false;
thread_local std::vector<uint8_t> diagnosticHookMap;
alpha::NativeGame *failureTrace=nullptr;
void dumpFailureTrace(){
    if(!failureTrace)return;
    auto &m=failureTrace->machine();auto &c=m.cpu;
    std::cerr<<"Failure trace frame="<<m.frame<<" pc="<<std::hex<<c.pc<<" last="<<c.instruction<<"\n";
    for(unsigned i=0;i<8;++i)std::cerr<<"D"<<i<<"="<<c.d[i]<<" A"<<i<<"="<<c.a[i]<<"\n";
    std::cerr<<"Native dispatch history:";for(unsigned i=0;i<64;++i)std::cerr<<" "<<c.history[(c.historyAt+i)%64];
    std::cerr<<"\nGuest stack:";for(unsigned i=0;i<16;++i)std::cerr<<" "<<((uint32_t(m.Read16(c.a[7]+4*i))<<16)|m.Read16(c.a[7]+4*i+2));std::cerr<<std::dec<<"\n";
}
bool holdOriginalCamera(cps2recomp::M68K &c,uint32_t pc){
    // Development-only cycle trace: hold the original camera at its entry,
    // after the game's earlier per-frame services may have cleared its flag.
    if(pc==cameraEntry&&cameraHeld)c.bus.Write8(cameraHeld,1);
    if(goldCamera&&pc==cameraEntry+4){
        c.d[0]=(c.d[0]&0xFFFF0000u)|(448+96);c.d[1]=(c.d[1]&0xFFFF0000u)|(448+288);
    }
    if(pc==pairLeft||pc==pairRight)++heldPairCalls;
    return originalHook(c,pc);
}

void need(bool ok,const std::string &why){if(!ok)throw std::runtime_error(why);}
std::vector<uint8_t> read(const std::filesystem::path &p){std::ifstream f(p,std::ios::binary);need(bool(f),"Missing fixture");return {std::istreambuf_iterator<char>(f),{}};}
void picture(const std::filesystem::path &p,const alpha::SceneFrame &frame){
    std::ofstream f(p,std::ios::binary);f<<"P6\n"<<frame.width<<" "<<frame.height<<"\n255\n";
    for(auto c:frame.pixels){char rgb[]={char(c),char(c>>8),char(c>>16)};f.write(rgb,3);}need(bool(f),"Capture failed");
}
int main(int argc,char **argv)try{
    if(argc!=4)return 2;need(sodium_init()>=0,"Sodium init");
    auto assets=std::make_shared<alpha::Assets>(argv[1]);
    if(assets->hyper){cameraEntry=0x786D6;cameraHeld=0xFF31C5;keepEntry=0x6CF40;pairEntry=0x6CFF6;pairLeft=0x6D028;pairRight=0x6D046;}
    if(assets->upper){cameraEntry=0x2F37C;cameraHeld=0xFF31C5;keepEntry=0x526D6;pairEntry=0x52784;pairLeft=0x527B6;pairRight=0x527D4;}
    if(assets->gold){cameraEntry=0xFA94;cameraHeld=0;keepEntry=0x3BB96;pairEntry=0x3BC5C;pairLeft=0x3BC88;pairRight=0x3BCA6;
        halfOffset=0x12A;edgeOffset=0x13D;computerOffset=0xA4;roundStep=4;projectileStride=0x80;projectileCount=16;goldCamera=true;}
    auto fixture=alpha::DecodeStateWithFrame(read(argv[2])).state;
    alpha::NativeGame game(assets);game.load(fixture);
    failureTrace=&game;std::atexit(dumpFailureTrace);
    need(!game.wideGameplay(),"Old snapshot did not retain original arena");
    const auto narrow=game.save();need(narrow[8]==6,"Wide arena snapshot schema");
    auto &m=game.machine();
    std::cout<<"Fixture frame="<<m.frame<<" mode="<<m.Read16(0xFF8000)<<","<<m.Read16(0xFF8004)<<","<<m.Read16(0xFF8008)
        <<" actors="<<m.Read16(0xFF8412)<<","<<m.Read16(0xFF8812)<<" half="<<m.Read16(0xFF8400+halfOffset)<<","<<m.Read16(0xFF8800+halfOffset)
        <<" camera="<<m.Read16(0xFF82A2)<<" ends="<<m.Read16(0xFF82C4)<<","<<m.Read16(0xFF82C6)<<std::endl;
    need(m.Read16(0xFF8000)==2&&m.Read16(0xFF8004)==4&&m.Read16(0xFF8008)==roundStep,"Fixture is not a fight");
    {
        alpha::NativeGame oracle(assets);oracle.load(narrow);
        oracle.machine().cpuMode=cps2recomp::M68K::Mode::Blocks;
        oracle.machine().soundMode=cps2recomp::Z80::Mode::Blocks;
        for(unsigned n=0;n<90;++n){auto a=game.step({2,1}),b=oracle.step({2,1});
            need(game.save()==oracle.save()&&a.audio==b.audio&&std::equal(m.Picture(),m.Picture()+384*224,oracle.machine().Picture()),
                 "Original 4:3 differs from recovered reference at tick "+std::to_string(n));}
        std::cout<<"Original arena: 90/90 native/reference states, audio and pictures match."<<std::endl;
    }
    if(assets->gold){
        auto vectors=read("cache/tests/gold_dispatch_vectors.bin");
        need(vectors.size()>=12&&std::equal(vectors.begin(),vectors.begin()+8,"GDISPAT1"),"Gold original dispatch vectors");
        auto get=[](const uint8_t *p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);};
        const unsigned count=get(vectors.data()+8);need(vectors.size()==12+count*16,"Gold dispatch vector size");
        struct Reader {uint32_t pc,next;unsigned dest,base,index;};
        constexpr Reader readers[]={{0x3A8B6,0x3A8CE,1,1,1},{0x3BFE4,0x3BFFC,0,0,0},{0x3C514,0x3C52C,0,0,1}};
        auto &c=game.machine().cpu;unsigned cases=0;
        for(unsigned n=0;n<count;++n)for(const auto &reader:readers)for(unsigned flags=0;flags<32;++flags){
            const auto *v=vectors.data()+12+n*16;
            for(unsigned r=0;r<8;++r){c.d[r]=0xA1B20000+r;c.a[r]=0xFF6000+16*r;}
            c.a[reader.base]=get(v);c.d[reader.index]=0;c.pc=reader.pc;c.SetSR((c.SR()&0xFF00)|flags);
            const auto sr=c.SR();std::array<uint32_t,8> data,address;
            std::copy_n(c.d,8,data.begin());std::copy_n(c.a,8,address.begin());
            need(c.OwnHook(reader.pc)&&c.pc==reader.next&&c.a[reader.dest]==get(v+12)&&c.SR()==sr,"Gold indexed code pointer differs from original MIPS");
            for(unsigned r=0;r<8;++r)need(c.d[r]==data[r]&&(r==reader.dest||c.a[r]==address[r]),"Gold callback reader clobbered registers");++cases;
        }
        for(const auto &reader:readers){c.a[reader.base]=0x8D920;c.d[reader.index]=0;c.pc=reader.pc;
            need(!c.OwnHook(reader.pc),"Original-order Gold callback unexpectedly bypassed its original reader");}
        std::cout<<"Original PS2-derived callback readers: "<<cases<<" native cell/reader/CCR cases; original-order paths retained."<<std::endl;
    }
    unsigned clampCases=0,pairCases=0;
    for(bool wide:{false,true}){
        game.load(narrow);game.wideGameplay(wide);const auto base=game.save();
        for(unsigned actor:{0xFF8400u,0xFF8800u})for(int x:{360,380,400,420,440,460,480,600,780,800,820,840,860,880,900,920}){
            game.load(base);auto &b=game.machine();auto &c=b.cpu;
            b.Write16(0xFF8292,448);b.Write16(actor+0x12,x);b.Write16(actor+halfOffset,20);b.Write16(actor+4,0);
            if(!assets->gold)b.Write8(actor+0x2AE,0);c.a[5]=0xFF8000;c.a[6]=actor;c.a[7]=0xFF7000;
            c.CallGuest(keepEntry);
            const int left=448-(wide?64:0),right=left+(wide?512:384);
            need(b.Read16(actor+0x12)==std::clamp(x,left+20,right-20),"Recovered KeepIn did not honor physical edge");
            need(b.Read8(actor+edgeOffset)==(x<=left+20?1:x>=right-20?2:0),"Recovered edge flag differs");
            ++clampCases;
        }
        for(int first:{360,400,440,480,760,800,840,880})for(bool reverse:{false,true}){
            game.load(base);auto &b=game.machine();auto &c=b.cpu;
            const int x0=first+(reverse?50:0),x1=first+(reverse?0:50);
            b.Write16(0xFF8292,448);b.Write16(0xFF8412,x0);b.Write16(0xFF8812,x1);
            b.Write16(0xFF8400+halfOffset,20);b.Write16(0xFF8800+halfOffset,20);if(!assets->gold)b.Write8(0xFF86AE,0);
            c.a[5]=0xFF8000;c.a[6]=0xFF8400;c.a[7]=0xFF7000;c.CallGuest(pairEntry);
            const int left=448-(wide?64:0),right=left+(wide?512:384);
            int delta=first-20<left?left-(first-20):first+70>right?right-(first+70):0;
            need(b.Read16(0xFF8412)==x0+delta&&b.Read16(0xFF8812)==x1+delta,"Throw pair lost edge position/separation");++pairCases;
        }
    }
    std::cout<<"Original recovered clamp routines: "<<clampCases<<" player cases and "<<pairCases<<" held-pair cases passed."<<std::endl;
    unsigned pushCases=0;
    for(bool wide:{false,true})for(unsigned apart:{100,300,340,400}){
        game.load(narrow);game.wideGameplay(wide);auto &m=game.machine();auto &c=m.cpu;
        const unsigned x=448-(wide?64:0)+20-5,other=x+apart;
        m.Write16(0xFF8292,448);m.Write16(0xFF8412,x);m.Write16(0xFF8812,other);m.Write16(0xFF8400+halfOffset,20);
        m.Write16(0xFF8404,0x0202);m.Write16(0xFF8450,144);m.Write16(0xFF8850,144);
        m.Write8(0xFF8638,0);m.Write8(0xFF8430,0);m.Write8(0xFF8830,0);m.Write8(0xFF84AC,0);m.Write8(0xFF8AD8,0);m.Write8(0xFF8A75,0);m.Write8(0xFF853E,0);
        if(!assets->gold)m.Write8(0xFF86AE,0);
        c.a[5]=0xFF8000;c.a[6]=0xFF8400;c.a[7]=0xFF7000;c.CallGuest(keepEntry);
        need(m.Read16(0xFF8812)==other+(apart<336?5:0),"Arena width changed original pushback reach");++pushCases;
    }
    std::cout<<"Original combat pushback distance: "<<pushCases<<" near/far original/wide cases retained."<<std::endl;
    game.load(narrow);game.wideGameplay(true);
    constexpr unsigned stageNumbers[]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,21,22,24,25,26,27,28,29};
    unsigned cameraCases=0;
    for(auto stage:stageNumbers)for(int start:{0,256,320,448,560,640,1000}){
        if(assets->gold&&stage>=18)continue;
        auto &m=game.machine();auto &c=m.cpu;
        m.Write16(0xFF8100,stage*2);m.Write16(0xFF82C4,256);m.Write16(0xFF82C6,640);m.Write16(0xFF82A2,start);if(cameraHeld)m.Write8(cameraHeld,0);
        c.a[5]=0xFF8000;c.a[6]=0xFF8280;c.a[7]=0xFF7000;c.CallGuest(cameraEntry);
        // All measured extra inward margins are nonnegative and at most 36.
        // Every stage must keep the complete 512-column view inside its art.
        need(m.Read16(0xFF82A2)>=320&&m.Read16(0xFF82A2)<=576,"Wide camera escaped its stage envelope");++cameraCases;
    }
    std::cout<<"Original camera tracking: "<<cameraCases<<" stage/start-position cases inside the wide envelope."<<std::endl;
    game.load(narrow);game.wideGameplay(true);
    auto &b=game.machine();
    b.cpu.keepHistory=true;
    b.Write8(0xFF8400+computerOffset,0);b.Write8(0xFF8800+computerOffset,0);
    b.Write16(0xFF8410,0);b.Write16(0xFF8810,0);
    b.Write16(0xFF8412,500);b.Write16(0xFF8812,760);
    b.Write16(0xFF82A2,448);b.Write16(0xFF8292,448);
    const auto fightStart=game.save();alpha::WideScene scene;
    for(unsigned n=0;n<180;++n){scene.step(game,{2,1});
        if(n%30==0)std::cout<<"Walk "<<n<<" x="<<b.Read16(0xFF8412)<<","<<b.Read16(0xFF8812)<<" camera="<<b.Read16(0xFF8292)
            <<" edge="<<unsigned(b.Read8(0xFF8400+edgeOffset))<<","<<unsigned(b.Read8(0xFF8800+edgeOffset))<<std::endl;
    }
    const int camera=b.Read16(0xFF8292),x0=b.Read16(0xFF8412),x1=b.Read16(0xFF8812);
    need(x0<camera&&x1>camera+384,"Input-driven players still bounded to original 4:3 arena");
    need(x0>=camera-64&&x1<=camera+448,"Players escaped the wide arena");
    picture(std::string(argv[3])+"_both_edges.ppm",scene.picture());
    const auto saved=game.save();alpha::NativeGame cold(assets);cold.load(saved);
    need(cold.wideGameplay()&&cold.save()==saved,"Wide arena cold restore");
    auto bad=saved;bad.back()=2;crypto_hash_sha256(bad.data()+48,bad.data()+80,bad.size()-80);
    bool rejected=false;try{cold.load(bad);}catch(const std::exception&){rejected=true;}
    need(rejected&&cold.save()==saved,"Invalid authenticated arena changed active state");
    alpha::WideScene replay;
    for(unsigned n=0;n<90;++n){auto a=scene.step(game,{n%30<15?1u:2u,2}),d=replay.step(cold,{n%30<15?1u:2u,2});
        need(game.save()==cold.save()&&a.audio==d.audio&&scene.picture().pixels==replay.picture().pixels,"Wide arena replay differs");}
    auto corner=[&](bool right){
        game.load(saved);auto &m=game.machine();
        m.cpu.keepHistory=true;
        // A fixed original camera makes the exact old/new screen boundaries
        // observable while the real fighter, attack and throw code runs.
        if(cameraHeld)m.Write8(cameraHeld,1);m.Write16(0xFF82A2,448);m.Write16(0xFF8292,448);
        m.Write16(0xFF8410,0);m.Write16(0xFF8810,0);
        const int half0=m.Read16(0xFF8400+halfOffset),half1=m.Read16(0xFF8800+halfOffset),outer=right?896-half0:384+half0;
        m.Write16(0xFF8412,outer);m.Write16(0xFF8812,outer+(right?-1:1)*(half0+half1));
        m.Write16(0xFF8450,144);m.Write16(0xFF8850,144);
        originalHook=m.cpu.ownHook;heldPairCalls=0;m.cpu.ownHook=holdOriginalCamera;
        if(goldCamera){diagnosticHookMap.assign(m.cpu.ownHooked,m.cpu.ownHooked+m.cpu.ownHookedSize/2);diagnosticHookMap[(cameraEntry+4)/2]=1;m.cpu.ownHooked=diagnosticHookMap.data();}
        for(unsigned n=0;n<24;++n)scene.step(game,{});
        need(m.Read16(0xFF8292)==448,"Diagnostic camera was not held at original entry");
        need(right?m.Read16(0xFF8412)>m.Read16(0xFF8292)+384:m.Read16(0xFF8412)<m.Read16(0xFF8292),"Attacker did not stay beyond old boundary");
    };
    for(bool right:{false,true}){
        corner(right);auto &m=game.machine();const auto hp=m.Read16(0xFF8850);
        scene.step(game,{0x20,0});for(unsigned n=0;n<40;++n)scene.step(game,{});
        std::cout<<"Corner normal side="<<right<<" hp="<<hp<<"->"<<m.Read16(0xFF8850)<<std::endl;
        need(m.Read16(0xFF8850)<hp,"Normal attack failed beyond original boundary");
        bool thrown=false;
        for(unsigned buttons:assets->hyper||assets->gold?std::vector<unsigned>{0x30,0x20,0x40,0x100,0x200}:std::vector<unsigned>{0x30}){
            corner(right);auto &t=game.machine();const auto throwHp=t.Read16(0xFF8850);const unsigned direction=right?2u:1u;
            scene.step(game,{direction,0});scene.step(game,{direction,0});scene.step(game,{buttons|direction,0});
            for(unsigned n=0;n<100;++n){scene.step(game,{});if(n==18)picture(std::string(argv[3])+(right?"_right_throw.ppm":"_left_throw.ppm"),scene.picture());}
            std::cout<<"Corner throw side="<<right<<" command="<<std::hex<<buttons<<std::dec<<" hp="<<throwHp<<"->"<<t.Read16(0xFF8850)<<" held-pair calls="<<heldPairCalls<<std::endl;
            if(t.Read16(0xFF8850)<throwHp&&heldPairCalls){thrown=true;break;}
        }
        need(thrown,"Input-driven throw did not exercise original held-pair edge code");
    }
    for(bool left:{false,true}){
        corner(left);auto &m=game.machine();
        m.Write16(0xFF8812,left?384+m.Read16(0xFF8800+halfOffset):896-m.Read16(0xFF8800+halfOffset));
        for(unsigned n=0;n<20;++n)scene.step(game,{});
        const auto toward=left?2u:1u;
        unsigned spawned=0,extra=0,lastActive=0;int firstX=10000,lastX=-10000;
        for(unsigned n=0;n<280;++n){
            // Remove the target vertically to measure the projectile's actual
            // off-screen lifetime independently of a successful earlier hit.
            m.Write16(0xFF8816,400);m.Write8(0xFF8830,1);
            const unsigned p=n<2?4:n<4?4|toward:n==4?0x10|toward:0;
            scene.step(game,{p,0});
            for(unsigned i=0;i<projectileCount;++i){const uint32_t at=0xFF9400+i*projectileStride;
                if(m.Read8(at+1)!=1)continue;
                const int x=m.Read16(at+0x12);++spawned;lastActive=n;firstX=std::min(firstX,x);lastX=std::max(lastX,x);
                if(left?x<416:x>864)++extra;
            }
            if(n==100)picture(std::string(argv[3])+(left?"_left_projectile.ppm":"_right_projectile.ppm"),scene.picture());
        }
        std::cout<<"Projectile way="<<left<<" active="<<spawned<<" added-column ticks="<<extra<<" x="<<firstX<<".."<<lastX<<" last="<<lastActive<<std::endl;
        need(spawned&&extra&&lastActive<260,"Projectile did not traverse new columns and expire normally");
    }
    need(!game.machine().cpu.interpreted&&!game.machine().soundCpu.interpreted,"Wide gameplay interpreted instructions");
    std::cout<<"512-column input-driven movement, cold restore, invalid arena rejection and 90-frame state/audio/picture replay passed. Native interpreters=0/0."<<std::endl;
    {
        alpha::NativeGame boot(assets);boot.wideGameplay(true);alpha::WideScene view;
        std::map<unsigned,rhk::net::Pads> script;std::ifstream f(assets->hyper?"tests/hyper_match_inputs.txt":"tests/ro3_match_inputs.txt");std::string line;
        while(std::getline(f,line)){std::istringstream row(line);unsigned n,p1,p2;if(row>>n>>std::hex>>p1>>p2)script[n]={p1,p2};}
        rhk::net::Pads pads{};unsigned fights=0;
        for(unsigned n=0;n<2400;++n){if(auto it=script.find(n);it!=script.end())pads=it->second;view.step(boot,pads);fights+=view.stageLines()==224;}
        need(fights&&boot.wideGameplay()&&!boot.machine().cpu.interpreted&&!boot.machine().soundCpu.interpreted,"Wide cold boot did not reach native combat");
        std::cout<<"Wide rules enabled from power-on: 2400 native frames reached combat; interpreters=0/0."<<std::endl;
    }
    failureTrace=nullptr;return 0;
}catch(const std::exception&e){failureTrace=nullptr;std::cerr<<e.what()<<'\n';return 3;}
