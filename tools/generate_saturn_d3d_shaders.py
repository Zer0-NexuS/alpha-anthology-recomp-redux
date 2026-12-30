#!/usr/bin/env python3
"""Adapt the retained GPU kernels to Windows Direct3D/HLSL, offline.

The pinned source stays unchanged. Shader compilation validates shader code;
this does not execute, decode or translate any game CPU instruction at runtime.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
ROOT=Path(__file__).resolve().parents[1]
SOURCE=ROOT/'third_party/SaturnRecomp/runner/shaders'
OUT=ROOT/'src/saturn/shaders'
def sha(data):return hashlib.sha256(data).hexdigest()
def array_constructors(text):
 pattern=re.compile(r'\b(?:uint|int|float|bool)[234]?\[\d+\]\(')
 while (match:=pattern.search(text)):
  depth=1;end=match.end()
  while depth and end<len(text):
   depth+=(text[end]=='(')-(text[end]==')');end+=1
  if depth:raise ValueError('Unclosed array constructor')
  text=text[:match.start()]+'{'+text[match.end():end-1]+'}'+text[end:]
 return text
def native_canvas(name,text):
 def change(before,after):
  nonlocal text
  if text.count(before)!=1:raise ValueError('Native GPU anchor changed: '+before[:100])
  text=text.replace(before,after)
 if name=='vdp1':
  ramp=(ROOT/'src/power_meter_fill.inc').read_text().replace('ALPHA_METER_INLINE ','').replace('ALPHA_METER_UINT','uint')
  yellow=(ROOT/'src/saturn/max_yellow_fill.inc').read_text().replace('ALPHA_METER_INLINE ','').replace('ALPHA_METER_UINT','uint')
  change('[numthreads(8,8,1)]',ramp+yellow+'''
uint shaded_yellow_fill(uint address,int x)
{
    int a=int(ops[address+2u]),b=int(ops[address+6u]);
    int left=min(a,b),right=max(a,b);
    uint rightSide=ops[address+15u];
    int column=rightSide!=0u?right-x:x-left;
    return alpha_max_yellow_fill(uint(clamp(column,0,right-left)),uint(right-left+1),rightSide);
}

uint shaded_meter(uint address,uint value,int y)
{
    uint row=uint(max(y-int(ops[address+3u]),0));
    uint last=uint(max(int(ops[address+7u])-int(ops[address+3u]),0));
    uint base=ops[address+15u];
    if(ops[address+17u]!=0u){
        uint palette=ops[address+13u];
        if(row<3u||row>9u||(value!=palette+12u&&value!=palette+13u))return value;
        if(value==palette+13u)base>>=16u;
        row-=3u;last=6u;
    }
    return 0x8000u|alpha_power_meter_shade(base,5u,min(row,last),last);
}

[numthreads(8,8,1)]''')
  change('''                        if (hit && (pmod & 4u) != 0u)
                            src = gouraud(src, ops[z + 15u], uv);''','''                        if (hit && (flags & (1u << 26u)) != 0u)
                            src = shaded_yellow_fill(z,drawp.x);
                        else if (hit && (flags & (1u << 25u)) != 0u)
                            src = shaded_meter(z,src,drawp.y);
                        else if (hit && (pmod & 4u) != 0u)
                            src = gouraud(src, ops[z + 15u], uv);''')
  change('    uint pos = ty * tw + tx;', '    if ((flip & (1u << 24u)) != 0u) tx = 0u;\n    uint pos = ty * tw + tx;')
  start=text.index('                if (size == 1u) {');end=text.index('                mdst = 0u;',start)
  text=text[:start]+'''                for(uint lane=0u;lane<4u;++lane){
                    if(lane>=size)break;uint address=off+lane;
                    if((address>>1u)!=logical_pix)continue;
                    uint valueByte=(value>>(8u*(size-1u-lane)))&255u;
                    if((address&1u)==0u)dst=(dst&255u)|(valueByte<<8u);
                    else dst=(dst&65280u)|valueByte;
                }
'''+text[end:]
  change('''                    hit = quad_uv(drawsample,
                        vertex_xy(z,2u),
                        vertex_xy(z,4u),
                        vertex_xy(z,6u),
                        vertex_xy(z,8u), uv);''','''                    uint hud=(flags>>20u)&15u;
                    if(hud>=7u&&hud<=9u){
                        int2 at=drawp-int2(ops[z+2u],ops[z+3u]);
                        uint width=hud==9u?448u:272u;
                        hit=at.x>=0&&at.y>=0&&at.x<int(width)&&at.y<int(ops[z+12u]);
                        uint x=uint(max(at.x,0)),tx;
                        if(hud==9u)tx=x<64u?x:x<144u?63u:x<304u?x-80u:x<384u?223u:x-160u;
                        // Move the complete portrait-side backing with its
                        // portrait. Insert only an even-width interior strip;
                        // its two-column period retains the damage checker.
                        else if(hud==7u)tx=x<64u?x:x<144u?64u+((x-64u)&1u):x-80u;
                        else tx=x<128u?x:x<208u?127u-((207u-x)&1u):x-80u;
                        uint2 texel=uint2(tx,uint(at.y));
                        uv=(float2(texel)+0.5)/float2(uint2(ops[z+11u],ops[z+12u]));
                    }else hit = quad_uv(drawsample,
                        vertex_xy(z,2u),
                        vertex_xy(z,4u),
                        vertex_xy(z,6u),
                        vertex_xy(z,8u), uv);''')
 else:
  # Use explicit CRAM word addressing. The owner's captured SM5 compiler
  # output folded the byte helper's RGB555 index to nine word bits even in
  # RAMCTL mode 1, aliasing the upper 1024 colours onto the lower bank.
  first=text.index('float3 cram_colour(');last=text.index('float3 blend(',first)
  text=text[:first]+'''uint cram_word16(uint index)
{
    uint slot=index&2047u;
    if((vr(0x0e)&0x3000u)==0u)slot=slot&1023u;
    uint packedword=cram[(slot>>1u)+rotation_bank*1024u];
    uint rawword=(packedword>>((slot&1u)*16u))&65535u;
    return ((rawword&255u)<<8u)|(rawword>>8u);
}
float3 cram_colour(uint index)
{
    uint mode=(vr(0x0e)>>12u)&3u;
    if(mode==2u){
        uint packedword=cram[(index&1023u)+rotation_bank*1024u];
        return float3(float((packedword>>24u)&255u),float((packedword>>16u)&255u),float((packedword>>8u)&255u))/255.0;
    }
    return rgb555(cram_word16(index));
}
bool cram_msb(uint index)
{
    uint mode=(vr(0x0e)>>12u)&3u;
    if(mode==2u)return (cram[(index&1023u)+rotation_bank*1024u]&128u)!=0u;
    return (cram_word16(index)&32768u)!=0u;
}

'''+text[last:]
  # Bitmap X and Y wrap independently, including the negative coordinates in
  # the wider canvas. A flattened X/Y address carried X overflow into the
  # next row. Match the independent original sampler's signed line-scroll
  # domain, vertical-cell scroll and BMPNA's 256-entry palette-bank units.
  begin=text.index('Dot bitmap_dot(');end=text.index('Dot cell_dot(',begin)
  bitmap=text[begin:end]
  first=bitmap.index('    int x, y;');last=bitmap.index('    uint off, idx, p;',first)
  bitmap=bitmap[:first]+'''    int base_fx=fx,base_fy=fy,step_x=zx;
    bool line_scrolled=false;
    uint scr=vr(0x9a),sh=uint(n*8);
    bool lscx=(scr&(1u<<(sh+1u)))!=0u,lscy=(scr&(1u<<(sh+2u)))!=0u;
    bool lzmx=(scr&(1u<<(sh+3u)))!=0u;
    uint lss=(scr>>(sh+4u))&3u;
    if(lscx||lscy||lzmx){
        uint u=vr(0xa0u+uint(n*4)),l=vr(0xa2u+uint(n*4));
        uint addr=((u&7u)<<17)|(((l>>1)&0x7fffu)<<2);
        uint stride=(lscx?4u:0u)+(lscy?4u:0u)+(lzmx?4u:0u);
        addr+=(uint(screen.y)>>lss)*stride;
        int lx=0,ly=screen.y<<8,lz=zx;
        if(lscx){lx=int((v32(addr)>>8)&0x7ffffu);addr+=4u;}
        if(lscy){ly=int((v32(addr)>>8)&0x7ffffu);addr+=4u;}
        if(lzmx){lz=int((v32(addr)>>8)&0x7ffu);if(lz==0)lz=256;}
        base_fx=sext19(fx+lx);base_fy=sext19(fy+ly);step_x=lz;
        line_scrolled=true;
    }
    int frac_x=base_fx+screen.x*step_x;
    if(step_x==256)frac_x=background_travel_x(n,base_fx,screen.x,frac_x);
    uint vcell_y=vcell_scroll_y(n,base_fx,frac_x);
    int x=(frac_x>>8)&(bw-1);
    int y=((base_fy+int(vcell_y)+(line_scrolled?0:screen.y*zy))>>8)&(bh-1);

'''+bitmap[last:]
  if bitmap.count('(palbank<<4)') not in (1,2):raise ValueError('Bitmap palette-bank anchor changed')
  bitmap=bitmap.replace('(palbank<<4)','(palbank<<8)')
  text=text[:begin]+bitmap+text[end:]
  change('    bool spnormal=sp!=0u&&(sprgb||cd!=((1u<<uint(sptype<8u?(sptype==4u||sptype==6u?10:sptype==7u?9:11):sptype==8u?7:sptype==9u||sptype==10u||sptype==11u?6:8))-2u));','''    bool useSpriteWindow=(vr(0xe0)&0x10u)!=0u;
    bool normalShadow=!sprgb&&(sp&0x7fffu)!=0u&&cd==cmask[sptype]-1u;
    bool spnormal=sp!=0u&&(sprgb
        ? (sptype>=8u?(sp&255u)!=0u:sptype>=2u&&useSpriteWindow?(sp&0x7fffu)!=0u:true)
        : (sp&0x7fffu)!=0u&&!normalShadow);''')
  change('    colour=apply_offset(colour,l0);','''    if((lmask&0x20u)!=0u&&sppri>=((k0>>3u)&7u)&&
       (normalShadow||(!useSpriteWindow&&sw))){
        bool accepts=l0==6?sw:(vr(0xe2)&(1u<<uint(l0)))!=0u;
        if(accepts)colour=floor(round(colour*255.0)*0.5)/255.0;
    }
    colour=apply_offset(colour,l0);''')
  change('    uint base=which==0?0xc0u:0xc8u,lwt=which==0?0xd8u:0xdcu;','    y-=int(regs[785]);\n    uint base=which==0?0xc0u:0xc8u,lwt=which==0?0xd8u:0xdcu;')
  change('    if((vr(0)&3u)<2u){sx>>=1;ex>>=1;}return x>=sx&&x<=ex;','''    if((vr(0)&3u)<2u){sx>>=1;ex>>=1;}
    if(sx==0&&ex>=int(regs[786])-1){sx=0;ex=int(regs[256])-1;}
    else {sx+=int(regs[784]);ex+=int(regs[784]);}
    return x>=sx&&x<=ex;''')
  change('    int2 p=up/int(scale);float2 sample_position=float2(up)/float(scale);','''    int2 p=up/int(scale);int2 sourcep=p-int2(regs[784],regs[785]);
    float2 sample_position=float2(up)/float(scale)-float2(int2(regs[784],regs[785]));
    bool titleOutside=regs[789]==1u&&(sourcep.x<0||sourcep.x>=int(regs[786]));
    bool kanjiScene=regs[791]!=0u;
    bool kanjiOutside=kanjiScene&&(sourcep.x<0||sourcep.x>=int(regs[786]));
    if((vr(0)&0x8000u)==0u){scanout[up]=float4(0,0,0,1);return;}''')
  change('uint(p.y)*2u:0u);','uint(sourcep.y)*2u:0u);')
  change('        int2 samplep=p;','        int2 samplep=sourcep;')
  change('    const uint cmask[16]=','    if(titleOutside||kanjiOutside){sp=0u;mp=0u;}\n    const uint cmask[16]=')
  change('    for(int n=0;n<4;n++){','    for(int n=0;n<4;n++){\n        if((titleOutside||kanjiScene)&&n!=1)continue;')
  change('        int2 samplep=sourcep;','''        int2 samplep=sourcep;
        // Stage maps retain their original dot scale, Y coordinates and
        // parallax. Widening the canvas must not magnify a distant plane.
        if(titleOutside&&n==1)samplep.x=clamp(samplep.x,0,int(regs[786])-1);
        // Original 384x224 mode-menu bitmap, magnified equally in X and Y.
        // Crop only background texture above/below the complete logo.
        // NBG0's original scroll is +16; preserve the other layers/sprites.
        if(regs[789]==2u&&n==0)samplep=int2((p.x*3)/4-16,17+(p.y*3)/4);
        // The blue burst fills the wider Kanji framing from valid authored
        // pixels. Keep the centred foreground's proportions and full shape.
        if(kanjiScene&&n==1)samplep=int2(clamp(((p.x-36)*4)/5,0,351),clamp(28+((p.y-7)*4)/5,28,195));
        samplep.y=background_travel_y(n,samplep.y);
        // Project the middle 168 rows of the stock 384x224 finisher.
        // Account for the source origin on the standard canvas.
        if(n==1 && W==512 && regs[790]!=0u)
            samplep=int2((p.x*3)/4-(384-int(regs[786]))/2,
                         28+(p.y*3)/4-int(regs[785]));''')
  text=text.replace('Dot bitmap_dot(', (ROOT/'src/widescreen_travel.inc').read_text().replace('ALPHA_WIDE_FN ','')+'\n'+(OUT/'background_travel.hlsli').read_text()+'\nDot bitmap_dot(',1)
  change('void push_layer(', (OUT/'background_edge.hlsli').read_text()+'\nvoid push_layer(')
  change('    scanout[up]=float4(colour,1.0);','''    if(W==512&&regs[793]==STAGE_SKY_GAPS&&l0==5&&(colour.r+colour.g+colour.b)==0.0){
        colour=stage_sky_gap(sourcep,colour);
    }
    scanout[up]=float4(colour,1.0);''')
  change('    int fracx=scrollfx+screen.x*zoomx;', '    int fracx=scrollfx+screen.x*zoomx;\n    if(!rotation&&zoomx==256)fracx=background_travel_x(n,scrollfx,screen.x,fracx);')
  change('samplep-=int2(samplep.x%mzw,samplep.y%mzh);','samplep-=int2(((samplep.x%mzw)+mzw)%mzw,((samplep.y%mzh)+mzh)%mzh);')
  change('samplep=float2(p-int2(p.x%mzw,p.y%mzh));','samplep=float2(sourcep-int2(((sourcep.x%mzw)+mzw)%mzw,((sourcep.y%mzh)+mzh)%mzh));')
  change('la+=uint(p.y)*2u;','la+=uint(sourcep.y)*2u;')
  change('for(int q=px;q>=0;q--){','for(int q=px;q>=min(px,0);q--){')
 return text
def adapt(name):
 original=(SOURCE/(name+'.comp')).read_text();text=original
 text=re.sub(r'^#version[^\n]*\n','',text,count=1)
 text=re.sub(r'^layout\([^\n]*\)[^\n]*\n','',text,flags=re.M)
 for old,new in {'uvec2':'uint2','uvec3':'uint3','uvec4':'uint4','ivec2':'int2','ivec3':'int3','ivec4':'int4','vec2':'float2','vec3':'float3','vec4':'float4','uintBitsToFloat':'asfloat','floatBitsToUint':'asuint','fract':'frac','mix':'lerp','line':'alpha_line','pass':'alpha_pass','point':'alpha_point','sample':'alpha_sample','texture':'alpha_texture'}.items():text=re.sub(r'\b'+old+r'\b',new,text)
 text=re.sub(r'\b(v1ram|v2ram|cram|regs|ops|fb|meshfb|tiles|refs)\.d\[',r'\1[',text)
 text=array_constructors(text)
 text=re.sub(r'\b(float|int|uint|bool)([234])\(\s*([+-]?\d+(?:\.\d*)?[uUfF]?)\s*\)',lambda m:m[1]+m[2]+'('+','.join([m[3]]*int(m[2]))+')',text)
 text=re.sub(r'^const (uint|int|float) ',r'static const \1 ',text,flags=re.M)
 text=text.replace('uint rotation_bank=0u;','static uint rotation_bank=0u;')
 text=text.replace('void main()','[numthreads(8,8,1)]\nvoid main(uint3 gl_GlobalInvocationID : SV_DispatchThreadID)')
 text=re.sub(r'imageStore\(scanout,up,([^;]*?)\);',r'scanout[up]=\1;',text)
 shared='''// Generated from the pinned SaturnRecomp GPU kernel; see generation manifest.
bool2 equal(float2 a,float2 b){return a==b;}
bool2 lessThan(float2 a,float2 b){return a<b;}
'''
 if name=='vdp1':
  resources='''StructuredBuffer<uint> v1ram : register(t0);
StructuredBuffer<uint> regs : register(t1);
StructuredBuffer<uint> ops : register(t2);
StructuredBuffer<uint> tiles : register(t3);
StructuredBuffer<uint> refs : register(t4);
RWStructuredBuffer<uint> fb : register(u0);
RWStructuredBuffer<uint> meshfb : register(u1);
'''
 else:
  resources='''StructuredBuffer<uint> v2ram : register(t0);
StructuredBuffer<uint> cram : register(t1);
StructuredBuffer<uint> regs : register(t2);
StructuredBuffer<uint> fb : register(t3);
StructuredBuffer<uint> meshfb : register(t4);
RWTexture2D<float4> scanout : register(u0);
'''
  # Match the CPU oracle's exact 5-to-8-bit expansion and signed integer blend.
  before='''    float3 c = float3(float(p & 31u), float((p >> 5) & 31u), float((p >> 10) & 31u));
    return floor(c * 255.0 / 31.0 + 0.5) / 255.0;'''
  after='''    uint3 c=uint3(p&31u,(p>>5)&31u,(p>>10)&31u);
    return float3((c<<3)|(c>>2))/255.0;'''
  if text.count(before)!=1:raise ValueError('RGB expansion anchor changed')
  text=text.replace(before,after)
  text=text.replace('    return bottom + (top - bottom) * (float(topw) / 32.0);','    float3 a=round(top*255.0),b=round(bottom*255.0);\n    return (b+floor((a-b)*float(topw)/32.0))/255.0;')
  before='Dot d=(n<2&&(ch&2u)!=0u)?bitmap_dot(n,samplep,ch,vr(0x3c)):cell_dot(n,false,samplep);'
  if text.count(before)!=1:raise ValueError('Background dispatch anchor changed')
  text=text.replace(before,'Dot d;if(n<2&&(ch&2u)!=0u)d=bitmap_dot(n,samplep,ch,vr(0x3c));else d=cell_dot(n,false,samplep);')
 return resources+shared+native_canvas(name,text),sha(original.encode())
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--compiler',type=Path);a=p.parse_args();OUT.mkdir(exist_ok=True);records=[]
 names=['vdp1','vdp2','presentation','restore_canvas']
 for name in names:
  path=OUT/(name+'.hlsl')
  if name in ['vdp1','vdp2']:text,original_digest=adapt(name);path.write_text(text)
  else:text=path.read_text();original_digest=sha(text.encode())
  record=dict(name=name,source_sha256=original_digest,hlsl_sha256=sha(text.encode()),shader_model='5.0 player / 6.0 offline syntax validation',hardware_validated=False)
  # FXC keeps legacy effect/geometry keywords reserved even in a compute
  # shader. DXC accepts some of these, so its successful syntax check alone
  # does not establish compatibility with Windows D3DCompile.
  code=re.sub(r'/\*[\s\S]*?\*/|//[^\n]*','',text)
  legacy=re.findall(r'\b(?:pass|line|point|sample|texture|technique|technique10|technique11|sampler_state|stateblock)\b',code)
  if legacy:raise SystemExit(name+' uses an FXC-reserved identifier: '+','.join(sorted(set(legacy))))
  record['legacy_reserved_identifier_check']=True
  if a.compiler:
   binary=ROOT/'build/saturn_d3d_shaders'/(name+'.dxil');binary.parent.mkdir(exist_ok=True)
   run=subprocess.run([str(a.compiler),'-T','cs_6_0','-E','main','-HV','2021','-Ges','-O3','-Fo',str(binary),str(path)],capture_output=True,text=True)
   (binary.with_suffix('.log')).write_text(run.stdout+run.stderr)
   if run.returncode:raise SystemExit(name+' HLSL validation failed:\n'+run.stdout+run.stderr)
   record.update(offline_hlsl_validation=True,validation_binary_sha256=sha(binary.read_bytes()))
  records.append(record)
 header='#pragma once\nnamespace alpha::saturn::shaders {\n'
 for name in names:header+='inline constexpr char '+name+'[]=R"ALPHA_SHADER('+ (OUT/(name+'.hlsl')).read_text()+')ALPHA_SHADER";\n'
 (OUT/'embedded.h').write_text(header+'}\n')
 (ROOT/'evidence/saturn_d3d_shader_generation.json').write_text(json.dumps(dict(shaders=records,windows_d3d11_hardware_verified=False,software_player_fallback=False),indent=2)+'\n');print(json.dumps(records,indent=2))
if __name__=='__main__':main()
