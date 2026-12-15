#pragma once
#include "draw_packet.h"
#include "../gpu/preparation_lane.h"
#include <memory>
#include <limits>
namespace alpha::max {
using TileLists=std::vector<std::vector<std::uint32_t>>;
inline TileLists tileRows(const DrawPacket& packet,unsigned first,unsigned end){
 const unsigned columns=(packet.width+15)/16,rows=(packet.height+15)/16;
 if(!columns||end>rows||first>end)throw std::runtime_error("Invalid MAX tile rows");
 TileLists out((end-first)*columns);
 for(unsigned n=0;n<packet.commands.size();++n){const auto& c=packet.commands[n];
  auto value=[&](unsigned i){return std::bit_cast<std::int32_t>(c[i]);};
  int x0=std::min(value(43),value(50)),x1=std::max(value(43),value(50));
  int y0=std::min(value(44),value(51)),y1=std::max(value(44),value(51));
  if(c[0]==0){x0=std::min(x0,value(57));x1=std::max(x1,value(57));y0=std::min(y0,value(58));y1=std::max(y1,value(58));}
  x0=std::max({x0,value(30),0});y0=std::max({y0,value(31),int(first*16)});
  x1=std::min({x1,value(32)+1,int(packet.width)});y1=std::min({y1,value(33)+1,int(packet.height),int(end*16)});
  if(x0>=x1||y0>=y1)continue;
  for(unsigned y=unsigned(y0)/16;y<=unsigned(y1-1)/16;++y)for(unsigned x=unsigned(x0)/16;x<=unsigned(x1-1)/16;++x)out[(y-first)*columns+x].push_back(n);
 }return out;
}
inline std::vector<std::uint32_t> flattenTiles(const TileLists& a,const TileLists& b){
 const size_t count=a.size()+b.size();std::vector<std::uint32_t> out(count*2);unsigned tile=0;
 for(const auto *part:{&a,&b})for(const auto& indices:*part){if(out.size()+indices.size()>16777216u)throw std::runtime_error("MAX tile command limit exceeded");out[tile*2]=unsigned(out.size());out[tile*2+1]=unsigned(indices.size());out.insert(out.end(),indices.begin(),indices.end());++tile;}return out;
}
class CommandPreparation {
 alpha::gpu::PreparationLane<TileLists> left_{2,"MAX command preparation A"},right_{3,"MAX command preparation B"};
public:
 void prepare(DrawPacket& packet){
  const unsigned rows=(packet.height+15)/16,split=rows/2;
  auto a=left_.start([&packet,split]{return tileRows(packet,0,split);});
  auto b=right_.start([&packet,split,rows]{return tileRows(packet,split,rows);});
  // Both futures must finish even if one reports invalid immutable input.
  std::exception_ptr error;TileLists first,last;
  try{first=a.get();}catch(...){error=std::current_exception();}
  try{last=b.get();}catch(...){if(!error)error=std::current_exception();}
  if(error)std::rethrow_exception(error);packet.tiles=flattenTiles(first,last);
 }
};
}
