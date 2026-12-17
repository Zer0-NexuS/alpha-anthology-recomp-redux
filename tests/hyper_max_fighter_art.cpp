#include "../src/hyper_max_health_hud.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>

int main(int argc,char **argv) try {
    if(argc!=2)return 2;
    const std::filesystem::path root=argv[1];
    std::ifstream map(root/"carte.txt");if(!map)throw std::runtime_error("Missing pinned fighter bank map");
    std::map<unsigned,unsigned> actors;std::string line;
    while(std::getline(map,line)){std::istringstream row(line);std::string kind;unsigned id,bank;
        if(row>>kind>>id>>bank&&kind=="perso")actors[id]=bank;}
    std::set<unsigned> banks,tiles;
    for(auto [id,bank]:actors)banks.insert(bank);
    for(auto bank:banks){
        std::ifstream input(root/("f"+std::to_string(bank)+".bin"),std::ios::binary);
        if(!input)throw std::runtime_error("Missing pinned fighter bank");
        char bytes[4];while(input.read(bytes,4)){
            uint32_t word=0;for(unsigned n=0;n<4;++n)word|=uint32_t(uint8_t(bytes[n]))<<(8*n);
            if(word==0xffffffffu)continue;
            const auto tile=word&0xfffffu;
            if(!alpha::hyper_max_hud::fighterArt(tile))throw std::runtime_error("A fighter tile can enter the HUD pass");
            tiles.insert(tile);
        }
    }
    for(auto tile:{0x69400u,0x69412u,0x6b600u,0x6b611u,0x6b620u,0x6b6f4u,0xbc6cfu,0xbbfffu})
        if(alpha::hyper_max_hud::fighterArt(tile))throw std::runtime_error("A portrait/name/bar was classified as a fighter");
    if(tiles.size()<300000||actors.size()<100)throw std::runtime_error("Incomplete original fighter atlas coverage");
    for(auto tile:{0x12c04u,0x3e33fu,0x3f40au,0x3f40eu}) {
        if(alpha::hyper_max_hud::fighterObject(tile,30))
            throw std::runtime_error("An original ROUND/KO matte entered the world pass");
        if(!alpha::hyper_max_hud::fighterObject(tile,0)||
           !alpha::hyper_max_hud::fighterObject(tile,20)||
           !alpha::hyper_max_hud::fighterObject(tile,22))
            throw std::runtime_error("A fighter palette can enter the upper HUD band");
    }
    std::cout<<"HYPER_MAX_FIGHTER_ART_PASS actors="<<actors.size()<<" banks="<<banks.size()<<" unique_tiles="<<tiles.size()<<" hud_examples_preserved=8\n";
}catch(const std::exception &error){std::cerr<<error.what()<<'\n';return 1;}
