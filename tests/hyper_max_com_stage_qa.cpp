// Native one-human/COM selection; diagnostic life replenishment only during traversal.
#define main existingHyperMaxSelectionMain
#include "hyper_max_select.cpp"
#undef main
int main(int argc,char **argv) try {
 if(argc!=3||sodium_init()<0)return 2;
 auto assets=std::make_shared<alpha::Assets>(argv[1]);Match match(assets,true);match.start({0,1});match.point({&eagle,nullptr});
 const Path out=argv[2];std::filesystem::create_directories(out);std::set<unsigned> found;
 for(unsigned delay=0;delay<1200&&found.size()<37;++delay){
  auto idle=match.game.save();match.press({kPunch1,0},74);const unsigned opponent=match.fighter(1);
  if(found.insert(opponent).second){
   const Path existing=out/("opponent-"+std::to_string(opponent));
   bool complete=std::getenv("ALPHA_QA_REUSE_VERIFIED_COMPLETED")&&std::filesystem::exists(existing/"poses.csv");
   for(const char *pose:{"center","left","left-jump","right","right-jump"})complete=complete&&(std::filesystem::exists(existing/(std::string(pose)+".png"))||std::filesystem::exists(existing/(std::string(pose)+".ppm")));
   if(complete){std::cout<<"COM_STAGE_REUSED opponent="<<opponent<<" delay="<<delay<<'\n'<<std::flush;match.game.load(idle);match.board().drawing=false;match.fields(1);continue;}
   for(unsigned n=0;n<30&&!match.screen(6,4);++n)match.press({kPunch1,0},38);
   check(match.screen(6,4),"Native COM route did not reach battle");
   for(unsigned n=0;n<600&&match.board().Read16(0xff800c)<4;++n)match.fields(1);
   auto& m=match.board();for(unsigned settle=0;settle<600;++settle){m.Write16(0xff8450,144);m.Write16(0xff8850,144);match.fields(1);}const unsigned stage=m.Read16(0xff8100)/2;
   const Path folder=out/("opponent-"+std::to_string(opponent));std::filesystem::create_directories(folder);
   std::ofstream trace(folder/"poses.csv");trace<<"pose,stage,field,camera,p1x,p2x,interpreted_main,interpreted_sound\n";
   auto keepAlive=[&](unsigned count,rhk::net::Pads pads={}){for(unsigned n=0;n<count;++n){m.Write16(0xff8450,144);m.Write16(0xff8850,144);match.fields(1,pads);}};
   auto capture=[&](const char *label){match.capture(folder/(std::string(label)+".ppm"));check(match.screen(6,4)&&m.Read16(0xff8100)/2==stage,"COM stage changed during traversal");trace<<label<<','<<stage<<','<<m.frame<<','<<m.Read16(0xff82a2)<<','<<m.Read16(0xff8412)<<','<<m.Read16(0xff8812)<<','<<m.cpu.interpreted<<','<<m.soundCpu.interpreted<<'\n';};
   capture("center");keepAlive(540,{kLeft,0});capture("left");keepAlive(8,{kUp,0});capture("left-jump");keepAlive(1080,{kRight,0});keepAlive(45);capture("right");keepAlive(8,{kUp,0});capture("right-jump");
   check(!m.cpu.interpreted&&!m.soundCpu.interpreted,"COM stage used fallback CPU");
   std::cout<<"COM_STAGE opponent="<<opponent<<" stage="<<stage<<" delay="<<delay<<" captured=5 health_assist=true\n"<<std::flush;
  }
  match.game.load(idle);match.board().drawing=false;match.fields(1);
 }
 std::cout<<"COM_STAGE_TOTAL "<<found.size()<<'\n';check(found.size()>=35,"Native random selection did not cover the roster");return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
