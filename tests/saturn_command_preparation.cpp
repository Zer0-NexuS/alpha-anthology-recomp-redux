// Parallel command geometry and queue lifetime checks; no pixel renderer.
#include "command_preparation.h"
#include <cstdio>
#include <cstring>
using namespace alpha::saturn;
static unsigned checks=0;
static void check(bool ok){++checks;if(!ok)throw std::runtime_error("Command preparation check failed");}
int main(){try{
 std::vector<saturn_vk_vdp1_op> ops(6);
 ops[0].kind=SATURN_VK_VDP1_QUAD;int xy[]{0,0,31,0,31,15,0,15};std::copy(std::begin(xy),std::end(xy),ops[0].xy);
 ops[1].kind=SATURN_VK_VDP1_ERASE;ops[1].xy[0]=ops[1].xy[1]=-20;ops[1].xy[2]=ops[1].xy[3]=0;
 ops[2].kind=SATURN_VK_VDP1_LINE;ops[2].xy[0]=510;ops[2].xy[1]=250;ops[2].xy[2]=520;ops[2].xy[3]=260;
 ops[3].kind=SATURN_VK_VDP1_FB_WRITE;ops[3].chr=1022;ops[3].tw=4;
 ops[4].kind=SATURN_VK_VDP1_QUAD;ops[4].flip=SATURN_VDP1_DIE;int iy[]{32,32,47,32,47,35,32,35};std::copy(std::begin(iy),std::end(iy),ops[4].xy);
 ops[5].kind=SATURN_VK_VDP1_ERASE;ops[5].xy[0]=ops[5].xy[2]=-50;ops[5].xy[1]=ops[5].xy[3]=-50;
 CommandPreparation preparation;
 auto a=preparation.start(0,ops),b=preparation.start(1,ops);auto source=a.get(),native=b.get();
 check(source.worker!=native.worker&&source.worker!=std::this_thread::get_id()&&native.worker!=std::this_thread::get_id());
 check(source.headers==native.headers&&source.references==native.references);
 for(unsigned tile=0;tile<512;++tile){std::vector<unsigned> want;
  if(tile<2)want.push_back(0);if(tile==0)want.push_back(1);if(tile==511)want.push_back(2);if(tile<32)want.push_back(3);if(tile==34||tile==66)want.push_back(4);
  auto at=source.headers[tile*2],count=source.headers[tile*2+1];check(count==want.size());check(at+count<=source.references.size());
  for(unsigned i=0;i<count;++i)check(source.references[at+i]==want[i]);
 }
 auto invalid=preparation.start(0,std::vector<saturn_vk_vdp1_op>(16385));bool rejected=false;try{invalid.get();}catch(const std::runtime_error&){rejected=true;}check(rejected);
 check(preparation.start(0,{}).get().references.empty());
 {CommandPreparation stopping;auto first=stopping.start(0,ops),second=stopping.start(1,ops);check(first.get().references==second.get().references);}
 std::printf("{\"passed\":true,\"checks\":%u,\"independent_tile_expectations\":512,\"two_distinct_preparation_threads\":true,\"exception_recovery\":true,\"shutdown\":true,\"cpu_pixel_rendering\":false}\n",checks);return 0;
}catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}}
