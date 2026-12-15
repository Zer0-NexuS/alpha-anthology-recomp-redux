// Independent original raster ink, before native menu placement.
#pragma once
#include <algorithm>
#include <array>
#include <vector>
#include <stdexcept>
#include <set>
#include <tuple>
struct GoldSelectionOracle155 {
 std::vector<uint32_t> portraits=std::vector<uint32_t>(512*64),actors=std::vector<uint32_t>(512*224),names=std::vector<uint32_t>(512*224);
 unsigned minimum=~0u,maximum=0,actorMinimum=~0u,actorMaximum=0;
 std::set<std::tuple<uint32_t,uint16_t,int,int>> objects;
 void begin(cps2recomp::Machine&m){m.video.markObjects=true;m.video.markLayers=0;m.video.panelObject=[](uint32_t t,uint16_t a){auto p=a&31;return !(t>=0x69000&&p>=2&&p<=7);};}
 void row(cps2recomp::Machine&m,int y){auto&v=m.video;auto wide=v.wide;auto place=v.placeObject;auto keeps=v.placeObjectKeepsY;auto mask=v.layerMask;auto objects=v.markObjects;auto layers=v.markLayers;auto pred=v.panelObject;
  v.wide={};v.layerMask=1;v.markObjects=true;v.markLayers=0;v.panelObject=[](uint32_t,uint16_t){return true;};v.placeObjectKeepsY=true;
  v.placeObject=[&](uint32_t t,uint16_t a,int&x,int&y){this->objects.emplace(t,a,x,y);unsigned p=a&31;bool yes=t>=0x69000&&p>=2&&p<=7;if(yes){minimum=std::min(minimum,t);maximum=std::max(maximum,t);}return yes;};std::array<uint32_t,384>row;v.RenderLine(y,row.data());
  if(y<64)for(unsigned x=0;x<384;++x)if(row[x]&0x40000000u){unsigned p=(row[x]>>24)&31,d=x+(p<=4?0:128);if(d<512)portraits[y*512+d]=row[x];}
  v.placeObject=[&](uint32_t t,uint16_t a,int&,int&){auto p=a&31;bool yes=t<0x68000&&(t<0x16a60||t>=0x16a70)&&p<=1;if(yes){actorMinimum=std::min(actorMinimum,t);actorMaximum=std::max(actorMaximum,t);}return yes;};v.RenderLine(y,row.data());
  for(unsigned x=0;x<384;++x)if(row[x]&0x40000000u){unsigned p=(row[x]>>24)&31,d=x+(p==0?0:128);if(d<512)actors[y*512+d]=row[x];}
  v.placeObject=[](uint32_t t,uint16_t a,int&,int&){return t>=0x69000&&(a&31)==27;};v.RenderLine(y,row.data());
  for(unsigned x=0;x<384;++x)if(row[x]&0x40000000u){unsigned d=x+(x<192?0:128);if(d<512)names[y*512+d]=row[x];}
  v.wide=wide;v.placeObject=place;v.placeObjectKeepsY=keeps;v.layerMask=mask;v.markObjects=objects;v.markLayers=layers;v.panelObject=pred;
 }
 unsigned check(const std::vector<uint32_t>&actual){unsigned count=0,bad=0,portraitBad=0,actorBad=0;
  for(unsigned i=0;i<portraits.size();++i)if((portraits[i]&0x40000000u)&&!(actual[i]&0x40000000u)){++count;if((portraits[i]&0xffffffu)!=(actual[i]&0xffffffu)){++bad;++portraitBad;}}
  for(unsigned i=0;i<actors.size();++i)if((actors[i]&0x40000000u)&&!((actual[i]&0x80000000u)&&((actual[i]>>24)&31)==27)){++count;if((actors[i]&0xffffffu)!=(actual[i]&0xffffffu)){++bad;++actorBad;}}
  for(unsigned i=0;i<names.size();++i)if(names[i]&0x40000000u){++count;if((names[i]&0xffffffu)!=(actual[i]&0xffffffu))++bad;}
  if(bad)throw std::runtime_error("Hidden-form native portrait/actor placement differs: "+std::to_string(bad)+" pixels (portraits="+std::to_string(portraitBad)+", actors="+std::to_string(actorBad)+")");return count;
 }
};
