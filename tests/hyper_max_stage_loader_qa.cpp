// Development-only stage selection at the original byte read, before the
// native code sets its stage register, family flags, loaders and tile caches.
#define main existingHyperMaxSelectionMain
#include "hyper_max_select.cpp"
#undef main
int alpha_qa_hyper_stage_requested=-1;
extern "C" unsigned alpha_qa_hyper_stage_override(cps2recomp::M68K& c,unsigned original){
 if(alpha_qa_hyper_stage_requested>=0&&c.Read(0xff8000,1)==2&&c.Read(0xff8008,1)<6)
  return unsigned(alpha_qa_hyper_stage_requested)*2;
 return original;
}
int main(int argc,char **argv)try{
 if(argc!=3||sodium_init()<0)return 2;auto assets=std::make_shared<alpha::Assets>(argv[1]);
 Match match(assets,std::getenv("ALPHA_QA_AUTHENTIC")==nullptr);match.start();match.point({&eagle,&maki});auto menu=match.game.save();
 for(unsigned stage:{10u,29u,36u,38u,39u}){
  match.game.load(menu);match.board().drawing=false;alpha_qa_hyper_stage_requested=int(stage);auto &m=match.board();
  for(unsigned n=0;n<30&&!match.screen(6,4);++n)match.press({kPunch1,kPunch1},38);
  check(match.screen(6,4),"Stage selector did not reach native battle");
  check(m.Read16(0xff8100)==stage*2&&m.Read16(0xff8174)==stage*2,"Native pending and live stages differ");
  for(unsigned n=0;n<800&&m.Read16(0xff800c)<4;++n)match.fields(1);match.fields(600);
  const auto out=Path(argv[2])/std::to_string(stage);std::filesystem::create_directories(out);std::ofstream trace(out/"poses.csv");trace<<"pose,stage,field,camera,left,right,interpreted_main,interpreted_sound\n";
  auto capture=[&](const char *label){match.capture(out/(std::string(label)+".ppm"));check(m.Read16(0xff8100)==stage*2,"Loaded stage changed during traversal");trace<<label<<','<<stage<<','<<m.frame<<','<<m.Read16(0xff82a2)<<','<<m.Read16(0xff82c4)<<','<<m.Read16(0xff82c6)<<','<<m.cpu.interpreted<<','<<m.soundCpu.interpreted<<'\n';};
  capture("center");match.fields(540,{kLeft,kLeft});capture("left");match.fields(8,{kUp,kUp});capture("left-jump");match.fields(1080,{kRight,kRight});match.fields(45);capture("right");match.fields(8,{kUp,kUp});capture("right-jump");
  check(!m.cpu.interpreted&&!m.soundCpu.interpreted,"Stage used CPU fallback");std::cout<<"HMAX_STAGE_LOADER "<<stage<<" captured=5 interpreted=0/0\n"<<std::flush;
 }
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
