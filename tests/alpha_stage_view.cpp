// Coverage of actual original native plane samples over every camera phase.
#include "../src/alpha_stage_view.h"
#include <array>
#include <vector>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <filesystem>
struct Fixture {
 std::array<int,6> meta{};std::vector<uint32_t> near,far;
 int progress()const{return meta[0]-meta[1];}
 explicit Fixture(const std::filesystem::path&p,int field){
  std::ifstream maps(p/(std::to_string(field)+".maps"),std::ios::binary);maps.read(reinterpret_cast<char*>(meta.data()),24);if(!maps)throw std::runtime_error("Missing native plane metadata");
  auto read=[&](int plane){std::vector<uint32_t> v(768*224);std::ifstream f(p/(std::to_string(field)+"-plane"+std::to_string(plane)+".pixels"),std::ios::binary);f.read(reinterpret_cast<char*>(v.data()),v.size()*4);if(!f||f.peek()!=EOF)throw std::runtime_error("Native768-column plane fixture changed");return v;};near=read(1);far=read(2);
 }
};
int main(int argc,char**argv)try{
 if(argc!=2)return 2;unsigned cases=0;int maximumStep=0;
 for(int stage:{2,8}){
  const auto folder=std::filesystem::path(argv[1])/("extended-planes"+std::to_string(stage));Fixture left(folder,2600),right(folder,3400);int previous=-1;
  for(int p=left.progress();p<=right.progress();++p){
   const auto view=alpha::stage_view::alphaView(stage,p+256,256,640);if(view.actors)throw std::runtime_error("Finite scenery fit changed actor camera");
   const int nearOrigin=p-view.background,farOrigin=p/2-view.far;
   const Fixture&source=std::abs(nearOrigin-(left.progress()-left.meta[4]))<=std::abs(nearOrigin-(right.progress()-right.meta[4]))?left:right;
   const int nx=128+nearOrigin-(source.progress()-source.meta[4]),fx=128+farOrigin-(source.progress()/2-source.meta[5]);
   if(nx<0||fx<0||nx+512>768||fx+512>768)throw std::runtime_error("Native sample window outside retained original plane");
   for(int y=0;y<224;++y)for(int x=0;x<512;++x)if(!((source.near[y*768+nx+x]|source.far[y*768+fx+x])&0x80000000u))throw std::runtime_error("Native scenery gap stage="+std::to_string(stage)+" camera="+std::to_string(p)+" x="+std::to_string(x)+" y="+std::to_string(y));
   if(previous>=0){const int step=nearOrigin-previous;if(step<0||step>1)throw std::runtime_error("Nonuniform/corner-only background step");maximumStep=std::max(maximumStep,step);}previous=nearOrigin;++cases;
  }
 }
 std::cout<<"ALPHA_FINITE_PLANES passed=1 original_native_camera_phases="<<cases<<" exposed_pixels=0 maximum_background_step="<<maximumStep<<" actor_camera_unchanged=1\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
