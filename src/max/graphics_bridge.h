#pragma once
#include "command_preparation.h"
#include <functional>
#include <unordered_map>
namespace alpha::max {
// Ordered VM-side GE adapter. Only immutable encoded resources cross to the
// window thread. All pixel drawing, format decoding and filtering stay GPU-side.
class GraphicsBridge {
public:
 using Submit=std::function<void(DrawPacket&&)>;
 using Readback=std::function<std::vector<std::uint32_t>(std::uint32_t)>;
 GraphicsBridge(Submit,Readback,std::function<bool()> nativeWide={});~GraphicsBridge();
 GraphicsBridge(const GraphicsBridge&)=delete;
 void install();void flush();void cpuAccess(std::uint32_t,unsigned,bool);
 std::uint64_t batches()const{return batches_;}
 std::uint64_t primitives()const{return primitives_;}
private:
 struct Target {unsigned stride=0,width=0,height=0,format=0;std::uint64_t revision=0,shadow=0;bool gpuOwned=false;};
 struct Resource {std::uint32_t address=0,bytes=0,offset=0;};
 Submit submit_;Readback readback_;std::function<bool()> nativeWide_;CommandPreparation preparation_;
 std::unordered_map<std::uint32_t,Target> targets_;
 std::vector<Resource> resources_;DrawPacket pending_;
 std::uint32_t target_=0;unsigned stride_=0,format_=0;
 std::uint64_t batches_=0,primitives_=0,cpuReadbacks_=0;
 Target& target();void setTarget(std::uint32_t,unsigned,int);
 void draw(int,const psp_vertex*,int,const psp_draw_state&);
 unsigned snapshotTexture(const psp_draw_state&);
 static GraphicsBridge *active_;
 static int init(int,int);static void shutdown();static void setTargetCallback(std::uint32_t,std::uint32_t,int);
 static void drawCallback(int,const psp_vertex*,int,const psp_draw_state*);
 static void finishCallback();static void cpuCallback(std::uint32_t,std::uint32_t,int,void*);
 static const psp_render_backend backend_;
};
}
