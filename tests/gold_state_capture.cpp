// Private no-draw state inventory only, never a player or acceptance run.
#include "../src/native_game.h"
#include <sodium.h>
#include <fstream>
#include <map>
#include <sstream>
#include <iostream>
int main(int argc,char**argv)try{
 if(argc!=4||sodium_init()<0)return 2;auto a=std::make_shared<alpha::Assets>(argv[1]);if(!a->gold)throw std::runtime_error("Requires Gold");alpha::NativeGame g(a);g.wideGameplay(true);g.machine().drawing=false;
 std::map<unsigned,rhk::net::Pads>events;std::ifstream f(argv[2]);if(!f)throw std::runtime_error("Input missing");std::string line;while(std::getline(f,line)){std::istringstream s(line);unsigned n,x,y;if(s>>n>>std::hex>>x>>y)events[n]={x,y};}
 std::filesystem::path dir(argv[3]);std::filesystem::create_directories(dir);rhk::net::Pads p{};
 for(unsigned n=0;n<=7440;++n){if(auto it=events.find(n);it!=events.end())p=it->second;g.step(p);if(n==6360||n==7440){auto b=g.save();std::ofstream o(dir/(std::to_string(n)+".state"),std::ios::binary);o.write(reinterpret_cast<char*>(b.data()),b.size());std::cout<<n<<" mode="<<g.machine().Read16(0xff8000)<<","<<g.machine().Read16(0xff8004)<<","<<g.machine().Read16(0xff8008)<<'\n';}}
 if(g.machine().cpu.interpreted||g.machine().soundCpu.interpreted)throw std::runtime_error("Unexpected interpreter");
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
