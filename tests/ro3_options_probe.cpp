#include "../src/native_game.h"
#include <iostream>
int main(int argc,char **argv)try{
    if(argc!=2)return 2;auto a=std::make_shared<alpha::Assets>(argv[1]);alpha::NativeGame game(a);
    unsigned previous=~0u;
    for(unsigned n=0;n<400;++n){rhk::net::Pads p;if(n>=90&&n<94)p.p1=0x400;if(n>=180&&n<184)p.p1=0x10;game.step(p);
        auto &m=game.machine();unsigned mode=m.Read16(0xFF8000);
        if(mode!=previous){std::cout<<"tick="<<n<<" mode="<<mode<<" rules=";
            for(unsigned at:{0xFF80A1,0xFF80A0,0xFF80A3,0xFF80A2,0xFF80DF,0xFF80DE,0xFF80A5,0xFF4111,0xFF4110,0xFF41A4,0xFF41A7,0xFF41A6})std::cout<<unsigned(m.Read8(at))<<",";
            std::cout<<" cursor="<<unsigned(m.Read8(0xFF4001))<<std::endl;previous=mode;}
    }
}catch(const std::exception&e){std::cerr<<e.what()<<"\n";return 3;}
