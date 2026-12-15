// Original UI random cells; no game-memory writes or selection replacements.
#include "../src/native_game.h"
#include <sodium.h>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>

int main(int argc,char**argv)try{
    if(argc!=3||sodium_init()<0)return 2;
    auto assets=std::make_shared<alpha::Assets>(argv[1]);
    if(std::string(assets->key())!="alpha3")throw std::runtime_error("Requires Alpha3");
    alpha::NativeGame game(assets);const auto folder=std::filesystem::path(argv[2]);
    std::vector<unsigned> ryu;std::ifstream navigation(folder/"navigation.txt");std::string line;
    while(std::getline(navigation,line)){
        std::istringstream row(line);unsigned id;row>>id;if(id)continue;
        std::string word;bool p2=false;while(row>>word){if(word=="P2")p2=true;else if(word=="P1")p2=false;else if(p2)ryu.push_back(std::stoul(word));}break;
    }
    if(ryu.empty())throw std::runtime_error("Missing original player2 Ryu route");
    std::vector<std::vector<unsigned>> randomPaths;std::ifstream random(folder/"random-navigation.txt");
    while(std::getline(random,line)){std::istringstream row(line);unsigned player,d;row>>player;std::vector<unsigned> path;while(row>>d)path.push_back(d);if(player==0)randomPaths.push_back(path);}
    if(randomPaths.empty())throw std::runtime_error("Missing original player1 random cells");
    for(unsigned f=0;f<560;++f){rhk::net::Pads pads{};if(f>=360&&f<363)pads.p1=0x400;if(f>=430&&f<433)pads.p1=0x10;if(f>=500&&f<503)pads.p2=0x400;game.step(pads);}
    auto root=game.save();std::set<unsigned> found;std::ofstream results(folder/"hidden-navigation.txt");
    for(unsigned route=0;route<randomPaths.size()&&found.size()<3;++route){
        game.load(root);const auto&path=randomPaths[route];
        const unsigned length=std::max(path.size(),ryu.size());
        for(unsigned step=0;step<length;++step)for(unsigned f=0;f<40;++f){rhk::net::Pads pads{};if(f<2){if(step<path.size())pads.p1=path[step];if(step<ryu.size())pads.p2=ryu[step];}game.step(pads);}
        std::cout<<"ORIGINAL_RANDOM route="<<route<<" cell="<<unsigned(game.machine().Read8(0xff843e))<<" release="<<unsigned(game.machine().Read8(0xff80f0))<<","<<unsigned(game.machine().Read8(0xff80f1))<<std::endl;
        if(!(game.machine().Read8(0xff843e)&32))throw std::runtime_error("Route did not reach native random cell");
        std::set<unsigned> seen;
        for(unsigned wait=0;wait<1200&&found.size()<3;++wait){
            const unsigned preview=game.machine().Read8(0xff8503);seen.insert(preview);
            if((preview==21||preview==30||preview==31)&&!found.contains(preview)){
                auto current=game.save();
                for(unsigned f=0;f<64;++f){rhk::net::Pads pads{};if(f<3||(f>=30&&f<33))pads.p1=pads.p2=0x10;game.step(pads);}
                const unsigned chosen=game.machine().Read8(0xff8503),other=game.machine().Read8(0xff8903);
                if((chosen==21||chosen==30||chosen==31)&&other==0&&!found.contains(chosen)){
                    std::map<unsigned,rhk::net::Pads> timeline;
                    timeline[360].p1=0x400;timeline[363]={};timeline[430].p1=0x10;timeline[433]={};timeline[500].p2=0x400;timeline[503]={};
                    for(unsigned step=0;step<length;++step){rhk::net::Pads pads{};if(step<path.size())pads.p1=path[step];if(step<ryu.size())pads.p2=ryu[step];timeline[560+step*40]=pads;timeline[562+step*40]={};}
                    const unsigned confirm=560+length*40+wait;
                    timeline[confirm]={0x10,0x10};timeline[confirm+3]={};timeline[confirm+30]={0x10,0x10};timeline[confirm+33]={};
                    std::ofstream file(folder/(std::to_string(chosen)+".txt"));file<<"# Original native random-cell choice: player1="<<chosen<<", player2=Ryu. No game-memory writes.\n";
                    for(auto [f,pads]:timeline)file<<std::dec<<f<<' '<<std::hex<<pads.p1<<' '<<pads.p2<<'\n';
                    found.insert(chosen);results<<chosen<<' '<<route<<' '<<wait<<' '<<confirm<<'\n';results.flush();
                    std::cout<<"ORIGINAL_HIDDEN_CHOICE character="<<chosen<<" player2="<<other<<" confirm="<<confirm<<" wait="<<wait<<std::endl;
                }
                game.load(current);
            }
            game.step({});
        }
        std::cout<<"RANDOM_PREVIEWS route="<<route<<" ids=";for(auto id:seen)std::cout<<id<<',';std::cout<<std::endl;
    }
    if(game.machine().cpu.interpreted||game.machine().soundCpu.interpreted)throw std::runtime_error("Interpreter used");
    std::cout<<"ORIGINAL_HIDDEN_CHOICES found="<<found.size()<<" game_memory_writes=0 interpreted=0/0\n";
    return found.size()==3?0:1;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
