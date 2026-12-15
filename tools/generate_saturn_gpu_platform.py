#!/usr/bin/env python3
"""Generate GPU-only platform copies. Pinned source and CPU oracle stay intact."""
from pathlib import Path
import hashlib,json,re
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/saturn_gpu_platform'
def masked(s):
 return re.sub(r'/\*[\s\S]*?\*/|//[^\n]*|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'',lambda m:' '*len(m[0]),s)
def function(s,name):
 m=re.search(r'(?m)^(?:static\s+)?(?:inline\s+)?(?:void|int|uint8_t|uint16_t|uint32_t)\s+'+name+r'\s*\(',s)
 if not m:raise ValueError('Missing function '+name)
 mask=masked(s);start=mask.index('{',m.end());depth=1;end=start+1
 while depth:depth+=(mask[end]=='{')-(mask[end]=='}');end+=1
 return m.start(),start,end
def replace_function(s,name,body,remove=False):
 a,b,e=function(s,name);return s[:a]+('' if remove else s[a:b]+'{\n'+body+'\n}')+s[e:]
def once(s,a,b):
 if s.count(a)!=1:raise ValueError('Anchor changed: '+a[:100])
 return s.replace(a,b)
def main():
 OUT.mkdir(parents=True,exist_ok=True);pinned=ROOT/'third_party/SaturnRecomp/runner/src/vdp1.c';s=pinned.read_text()
 # Retain command walking, clip registers and scheduling. Delete CPU texel,
 # blending, shading, pixel-write and interpolation implementations entirely.
 a,b,e=function(s,'quad');body=s[b:e];opbegin=body.index('    {\n        saturn_vk_vdp1_op op;');opend=body.index('    /* Left edge',opbegin)
 s=replace_function(s,'quad',body[opbegin:opend]+'\n    c->s->master.halted=1;c->s->master.fault="Required GPU command sink is unavailable";')
 # The retained GPU branch incorrectly measured an edge across the top of
 # the quad as its height. Axis-aligned sprites therefore charged one row.
 # Device scheduling must use the A-D/B-C edge span; this is command geometry,
 # never a CPU texel scan or a CPU pixel-rendering fallback.
 s=once(s,'            int32_t side = abs(yb - ya);\n            if (abs(yc - yd) > side) side = abs(yc - yd);','            int32_t side = abs(yd - ya);\n            if (abs(yc - yb) > side) side = abs(yc - yb);')
 for name in ['pixprobe','put','put_replace','texel','shade']:
  s=replace_function(s,name,'',remove=True)
 s=replace_function(s,'vdp1_build_interp','(void)s;(void)num;(void)den;')
 s=once(s,'    if (interp_on < 0) interp_on = getenv("SATURN_INTERP") != NULL;','    interp_on = 0; /* No CPU-generated intermediate frame in the player. */')
 start=s.index('    /* SATURN_V1FB=frame:');end=s.index('    /* SATURN_V1HIST=',start);s=s[:start]+s[end:]
 s=once(s,'                    for (int32_t t = 0; t <= n; t++)\n                        put(&c, x0 + (x1 - x0) * t / n, y0 + (y1 - y0) * t / n,\n                            colr, pmod);','                    s->master.halted=1;s->master.fault="Required GPU line sink is unavailable";')
 a,b,e=function(s,'vdp1_erase');body=s[b:e];end=body.index('    /* Nothing latched yet');s=replace_function(s,'vdp1_erase',body[1:end]+'    s->master.halted=1;s->master.fault="Required GPU erase sink is unavailable";')
 # The host creates the capture before the first game field. System reset may
 # request an erase during construction, when the hardware buffers are zero.
 s=s.replace('    s->master.halted=1;s->master.fault="Required GPU erase sink is unavailable";','    if(s->frames){s->master.halted=1;s->master.fault="Required GPU erase sink is unavailable";}')
 # Private placement needs original include paths supplied by the builder.
 if any(re.search(r'\b'+name+r'\s*\(',masked(s)) for name in ['put','put_replace','texel','shade','pixprobe']):raise ValueError('CPU pixel operation remains')
 (OUT/'vdp1_gpu.c').write_text(s)
 bus=Path('/tmp/alpha-saturn-reference/bus.c');s=bus.read_text();s='#include "gpu_capture.h"\n'+s
 from generate_saturn_mednafen import adapt_bus
 s=adapt_bus(s)
 s=once(s,'    return ram_ptr(s, a & 0x07FFF000u, 0x1000u);','    alpha_saturn_gpu_framebuffer_read(s,a & 0x07FFF000u,0x1000u);\n    return ram_ptr(s, a & 0x07FFF000u, 0x1000u);')
 # Reads synchronize GPU-owned source framebuffer only when it changed.
 for size in [1,2,4]:
  a=f'    uint8_t *p = ram_ptr(s, b, {size});';s=once(s,a,f'    alpha_saturn_gpu_framebuffer_read(s,b,{size});\n'+a)
  a=f'        vdp1_fb_bus_write(s, b, {size}u, v);';s=once(s,a,a+f'\n        alpha_saturn_gpu_material_write(s,b,{size});')
 (OUT/'bus_gpu.c').write_text(s)
 # Geometry metadata only; the VDP2 CPU rasterizer is absent from this build.
 vdp2=ROOT/'third_party/SaturnRecomp/runner/src/vdp2.c';s=vdp2.read_text();a,b,e=function(s,'vdp2_display_size');geometry='#include "saturn.h"\n#define VR(off) s->vdp2_reg[(off)>>1]\n'+s[a:e]+'\n';(OUT/'vdp2_geometry.c').write_text(geometry)
 records={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in OUT.glob('*.c')}
 (ROOT/'evidence/saturn_gpu_platform_generation.json').write_text(json.dumps(dict(pinned_vdp1_sha256=hashlib.sha256(pinned.read_bytes()).hexdigest(),generated=records,cpu_raster_functions_removed=True,runtime_decoder_added=False),indent=2)+'\n')
 print(json.dumps(records,indent=2))
if __name__=='__main__':main()
