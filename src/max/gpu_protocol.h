#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <stdexcept>
extern "C" {
#include <psprecomp/render.h>
}
namespace alpha::max {
// Fixed-width, pointer-free command ABI. 21 vertex words follow 43 state
// words. Texture bytes and the captured CLUT remain original encoded data.
using DrawCommand=std::array<std::uint32_t,64>;
inline DrawCommand command(unsigned primitive,const psp_vertex *v,unsigned count,const psp_draw_state& s,unsigned targetFormat,unsigned width,unsigned height){
 if((primitive==0&&count!=3)||(primitive==1&&count!=2)||primitive>1||targetFormat>3||s.tex_fmt<0||s.tex_fmt>7||width>512||height>272)throw std::runtime_error("Unsupported MAX GPU drawing contract");
 DrawCommand o{};std::uint32_t state[]{primitive,targetFormat,width,height,s.tex_addr,unsigned(s.tex_bw),unsigned(s.tex_w),unsigned(s.tex_h),unsigned(s.tex_fmt),unsigned(s.tex_swizzle),unsigned(s.tex_clamp_u),unsigned(s.tex_clamp_v),unsigned(s.tex_func),unsigned(s.tex_alpha),unsigned(s.tex_double),s.tex_env,unsigned(s.clut_fmt),unsigned(s.clut_shift),unsigned(s.clut_mask),unsigned(s.clut_start),unsigned(s.blend),unsigned(s.blend_src),unsigned(s.blend_dst),unsigned(s.blend_op),s.blend_sfix,s.blend_dfix,unsigned(s.atest),unsigned(s.atest_func),unsigned(s.atest_ref),unsigned(s.atest_mask),unsigned(s.sc_x0),unsigned(s.sc_y0),unsigned(s.sc_x1),unsigned(s.sc_y1),unsigned(s.gouraud),unsigned(s.clear),unsigned(s.clear_color),unsigned(s.clear_alpha),unsigned(s.clear_depth),unsigned(s.ztest),unsigned(s.zfunc),unsigned(s.zwrite),unsigned(s.tex_enable)};
 static_assert(sizeof(state)==43*4);std::copy(std::begin(state),std::end(state),o.begin());
 for(unsigned i=0;i<count;++i){if(v[i].x < -8192||v[i].x>8192||v[i].y < -8192||v[i].y>8192)throw std::runtime_error("MAX GPU coordinate outside verified range");unsigned b=43+i*7;o[b]=unsigned(v[i].x);o[b+1]=unsigned(v[i].y);o[b+2]=std::bit_cast<std::uint32_t>(v[i].z);o[b+3]=v[i].rgba;o[b+4]=std::bit_cast<std::uint32_t>(v[i].u);o[b+5]=std::bit_cast<std::uint32_t>(v[i].v);o[b+6]=unsigned(v[i].behind);}
 const bool haveDepth=s.zaddr&&s.zbw>0;o[38]=s.clear_depth&&haveDepth;o[39]=s.ztest&&haveDepth;return o;
}
}
