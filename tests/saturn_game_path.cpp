// Real filesystem and cross-thread SDL dialog callback integration. No guest
// machine or synthetic CPU execution is involved in first-run source setup.
#include "../src/saturn_game_path.h"
#include <iostream>
#include <thread>
static std::string selection;
static unsigned dialogMode,checks;
extern "C" void SDL_ShowOpenFileDialog(SDL_DialogFileCallback callback,void* userdata,SDL_Window*,const SDL_DialogFileFilter*,int,const char*,bool){
 std::thread([callback,userdata]{
  SDL_Delay(2);
  const char* files[]{dialogMode==0?selection.c_str():nullptr,nullptr};
  if(dialogMode==2){SDL_SetError("selector unavailable");callback(userdata,nullptr,0);}
  else callback(userdata,files,0);
 }).detach();
}
static void check(bool ok,const char* message){++checks;if(!ok)throw std::runtime_error(message);}
int main(int argc,char** argv){
 try{
  if(argc!=2||!SDL_Init(SDL_INIT_EVENTS))return 2;
  namespace f=alpha::saturn::files;auto root=std::filesystem::absolute(argv[1]);auto data=root/"data/saturn",prefs=root/"preferences";
  std::filesystem::create_directories(data);std::filesystem::create_directories(prefs);
  check(f::find(data,prefs).empty(),"missing source must request selection");
  auto selected=root/"chosen games"/f::path("零3 '$.chd");std::filesystem::create_directories(selected.parent_path());
  {std::ofstream out(selected,std::ios::binary);out<<"MComprHDfixture";}
  selection=f::utf8(selected);auto picked=f::choose(nullptr,data,prefs);
  check(picked&&*picked==selected,"cross-thread selection must preserve the complete UTF-8 path");
  check(f::find(data,prefs)==selected,"cold resolution must retain the external path");
  {std::ofstream out(data/"game.chd");out<<"MComprHDbundled";}
  check(f::find(data,prefs)==selected,"remembered source must take priority over a bundled path");
  dialogMode=1;check(!f::choose(nullptr,data,prefs),"cancel must not start a game");
  check(f::find(data,prefs)==selected,"cancel must preserve the previous source");
  dialogMode=2;bool failed=false;try{f::choose(nullptr,data,prefs);}catch(const std::exception& e){failed=std::string(e.what()).find("selector unavailable")!=std::string::npos;}
  check(failed,"selector error must be visible");check(f::find(data,prefs)==selected,"selector failure must preserve the previous source");
  auto invalid=root/"wrong.chd";{std::ofstream out(invalid);out<<"not a CHD";}
  failed=false;try{f::remember(prefs,invalid);}catch(...){failed=true;}
  check(failed,"non-CHD selection must be rejected");check(f::find(data,prefs)==selected,"invalid source must not replace the previous source");
  std::filesystem::remove(selected);check(f::find(data,prefs)==data/"game.chd","removed external source must fall back to bundled source");
  std::filesystem::remove(data/"game.chd");auto original=data/"Street Fighter Zero 3 (Japan).chd";{std::ofstream out(original);out<<"MComprHDnamed";}
  check(f::find(data,prefs)==original,"the original filename must not require renaming");
  std::filesystem::remove(original);original=root/"Street Fighter Zero 3 (Japan).chd";{std::ofstream out(original);out<<"MComprHDroot";}
  check(f::find(data,prefs)==original,"the game image beside the executable must be found");
  {std::ofstream out(prefs/"saturn-game.txt");out<<std::string(32769,'x');}
  check(f::find(data,prefs)==original,"oversized pointer must not block fallback");
  SDL_Quit();std::cout<<"{\"passed\":true,\"checks\":"<<checks<<",\"cross_thread_dialog\":true,\"cold_external_source\":true}\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
