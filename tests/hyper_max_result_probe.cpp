#define main existingHyperMaxSelectionMain
#include "hyper_max_select.cpp"
#undef main
int hyperResultProbe(int argc,char **argv)try{
 if((argc!=4&&argc!=6)||sodium_init()<0)return 2;
 const unsigned side=argc==6?std::stoul(argv[4]):0;
 const bool wide=argc==4||std::string_view(argv[5])=="wide";
 check(side<2,"Invalid result probe side");
 auto assets=std::make_shared<alpha::Assets>(argv[1]);Match match(assets,wide);
 const Path out=argv[2];std::filesystem::create_directories(out);const unsigned pick=std::stoul(argv[3]);
 auto dump=[&](const char *name){std::ofstream f(out/name,std::ios::binary);f.write(reinterpret_cast<const char*>(match.board().ram.data()),match.board().ram.size());};
 match.start();if(pick)match.point(side?std::array<const Fighter*,2>{nullptr,&fighters.at(pick-1)}:std::array<const Fighter*,2>{&fighters.at(pick-1),nullptr});
 auto &m=match.board();std::cout<<"SELECT a5="<<std::hex<<m.cpu.a[5]<<" a6="<<m.cpu.a[6]<<std::dec<<'\n';
 for(unsigned n=0;n<30&&!match.screen(6,4);++n)match.press({kPunch1,kPunch1},38);
 check(match.screen(6,4),"Missing native fight");match.fields(300);dump("before-ram.bin");
 std::array<unsigned,4> previous{};unsigned resultAt=0;
 for(unsigned n=0;n<7000;++n){
  rhk::net::Pads pads{};
  if(match.screen(6,4)){
   m.Write16(player[side]+0x50,144);if(int16_t(m.Read16(player[1-side]+0x50))>1)m.Write16(player[1-side]+0x50,1);
   const unsigned attack=(match.position(side)<match.position(1-side)?unsigned(kRight):unsigned(kLeft))|(n%32<4?unsigned(kPunch3):0);
   (side?pads.p2:pads.p1)=attack;
  }else if(resultAt&&n>resultAt+120)pads={n%12<4?unsigned(kDown):0,n%12<4?unsigned(kDown):0};
  match.fields(1,pads);const std::array state{unsigned(m.Read16(0xff8000)),unsigned(m.Read16(0xff8004)),unsigned(m.Read16(0xff8008)),unsigned(m.Read16(0xff800c))};
  if(state!=previous){std::cout<<"STATE "<<n;for(auto v:state)std::cout<<' '<<v;std::cout<<" pc="<<std::hex<<m.cpu.pc<<" a5="<<m.cpu.a[5]<<" a6="<<m.cpu.a[6]<<std::dec<<'\n';previous=state;}
  if(state[0]==2&&state[1]==14&&state[2]>=4&&!resultAt){resultAt=n+1;dump("result-ram.bin");}
  if(resultAt&&n==resultAt+90)match.capture(out/"results-top.ppm");
  if(resultAt&&n>resultAt+420){dump("result-bottom-ram.bin");match.capture(out/"results-bottom.ppm");break;}
 }
 check(resultAt&&!m.cpu.interpreted&&!m.soundCpu.interpreted,"Native result probe incomplete");
 std::cout<<"RESULT_PROBE_PASS selected="<<match.fighter(side)<<" side="<<side<<" wide="<<wide<<" opponent="<<match.fighter(1-side)<<" result="<<resultAt<<" native=0/0\n";
 return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
#ifndef ALPHA_HYPER_RESULT_PROBE_LIBRARY
int main(int argc,char **argv){return hyperResultProbe(argc,argv);}
#endif
