// Exercise the actual native selected-name reader, including every original
// table slot. Pair its unchanged entries with the pre-correction producer.
#include "../src/native_game.h"
#include <sodium.h>
#include <algorithm>
#include <fstream>
#include <iostream>

int main(int argc,char** argv)try{
    if(argc!=3||sodium_init()<0)return 2;
    auto assets=std::make_shared<alpha::Assets>(argv[1]);
    if(!assets->hyperMax)throw std::runtime_error("HYPER MAX assets required");
    alpha::NativeGame game(assets);auto& board=game.machine();
    std::ofstream out(argv[2]);out<<"table_index,video_sha256\n";
    for(unsigned index=0;index<80;++index){
        std::fill(board.videoRam.begin(),board.videoRam.end(),0);
        std::fill(board.ram.begin(),board.ram.end(),0);
        std::fill(std::begin(board.cpu.d),std::end(board.cpu.d),0);
        std::fill(std::begin(board.cpu.a),std::end(board.cpu.a),0);
        // Original work RAM stores pointer halfwords in PS2 recovery order.
        board.Write16(0xff4130,0);board.Write16(0xff4132,0x0190);
        board.cpu.a[5]=0xff8000;board.cpu.a[7]=0xff7ff0;
        board.cpu.d[0]=index;board.cpu.SetSR(0x2700);
        board.cpu.CallGuest(0x8cd4);
        if(board.cpu.interpreted)throw std::runtime_error("Native name lookup used fallback");
        if(std::none_of(board.videoRam.begin(),board.videoRam.end(),[](auto v){return v!=0;}))
            throw std::runtime_error("Name lookup fixture produced no tile writes");
        unsigned char digest[32];char hex[65];
        crypto_hash_sha256(digest,board.videoRam.data(),board.videoRam.size());
        sodium_bin2hex(hex,sizeof(hex),digest,sizeof(digest));out<<index<<','<<hex<<'\n';
    }
    if(!out)throw std::runtime_error("Name lookup audit write failed");
    std::cout<<"HYPER_MAX_NATIVE_NAME_TABLE_PASS entries=80 interpreted=0\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
