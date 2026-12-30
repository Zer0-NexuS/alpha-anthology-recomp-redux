#pragma once
namespace alpha::saturn::shaders {
inline constexpr char vdp1[]=R"ALPHA_SHADER(StructuredBuffer<uint> v1ram : register(t0);
StructuredBuffer<uint> regs : register(t1);
StructuredBuffer<uint> ops : register(t2);
StructuredBuffer<uint> tiles : register(t3);
StructuredBuffer<uint> refs : register(t4);
RWStructuredBuffer<uint> fb : register(u0);
RWStructuredBuffer<uint> meshfb : register(u1);
// Generated from the pinned SaturnRecomp GPU kernel; see generation manifest.
bool2 equal(float2 a,float2 b){return a==b;}
bool2 lessThan(float2 a,float2 b){return a<b;}

/* One invocation owns one VDP1 framebuffer coordinate. It replays the
 * resolved command stream in order, so destination reads (shadow and
 * half-transparency), mesh, erase and framebuffer persistence are race-free. */


static const uint FB_W = 512u;
static const uint FB_H = 256u;
static const uint FB_PIXELS = FB_W * FB_H;
static const uint OP_WORDS = 25u;
/* Keep synchronized with SATURN_VDP1_* in vulkan_renderer.h. */
static const uint DRAW_DIE = 1u << 16;
static const uint DRAW_DIL = 1u << 17;
static const uint DRAW_FIELD_SELECT = 1u << 18;

uint byte_at(uint a)
{
    uint w = v1ram[(a & 0x7ffffu) >> 2];
    return (w >> ((a & 3u) * 8u)) & 255u;
}

uint be16(uint a) { return (byte_at(a) << 8) | byte_at(a + 1u); }

float2 vertex_xy(uint z,uint offset) {
    uint2 v=uint2(ops[z+offset],ops[z+offset+1u]);
    return (ops[z+18u]&0x80000000u)!=0u ? asfloat(v) : float2(int2(v));
}
float cross2(float2 a, float2 b) { return a.x * b.y - a.y * b.x; }

bool triangle_uv(float2 p, float2 a, float2 b, float2 c,
                 float2 ta, float2 tb, float2 tc, out float2 uv)
{
    float2 v0 = b - a, v1 = c - a, v2 = p - a;
    float den = cross2(v0, v1);
    if (abs(den) < 0.00001) return false;
    float q = cross2(v2, v1) / den;
    float r = cross2(v0, v2) / den;
    float t = 1.0 - q - r;
    if (q < -0.001 || r < -0.001 || t < -0.001) return false;
    uv = ta * t + tb * q + tc * r;
    return true;
}

bool quad_uv(float2 p, float2 a, float2 b, float2 c, float2 d, out float2 uv)
{
    /* A VDP1 distorted sprite is walked from A->D and B->C, then across the
     * resulting span.  That is a bilinear quad, not the two affine triangles
     * we used before; the triangle split introduced a visible diagonal seam
     * and warped Sonic R's model textures.  Invert the same bilinear surface
     * here so the per-pixel compute path follows the hardware's forward map. */
    float2 e = b - a;
    float2 f = d - a;
    float2 g = a - b + c - d;
    float2 h = p - a;
    float k2 = cross2(g, f);
    float k1 = cross2(e, f) + cross2(h, g);
    float k0 = cross2(h, e);
    float roots[2];
    int root_count = 0;

    if (abs(k2) < 0.00001) {
        if (abs(k1) >= 0.00001) {
            roots[0] = -k0 / k1;
            root_count = 1;
        }
    } else {
        float disc = k1 * k1 - 4.0 * k0 * k2;
        if (disc >= -0.00001) {
            float r = sqrt(max(disc, 0.0));
            roots[0] = (-k1 - r) / (2.0 * k2);
            roots[1] = (-k1 + r) / (2.0 * k2);
            root_count = 2;
        }
    }

    for (int i = 0; i < root_count; ++i) {
        float v = roots[i];
        float2 den = e + g * v;
        float u;
        if (abs(den.x) > abs(den.y)) {
            if (abs(den.x) < 0.00001) continue;
            u = (h.x - f.x * v) / den.x;
        } else {
            if (abs(den.y) < 0.00001) continue;
            u = (h.y - f.y * v) / den.y;
        }
        if (u >= -0.001 && u <= 1.001 && v >= -0.001 && v <= 1.001) {
            uv = clamp(float2(u, v), float2(0.0,0.0), float2(1.0,1.0));
            return true;
        }
    }

    /* Degenerate and self-crossing command lists still need deterministic
     * coverage.  Retain the old split only as a fallback for those cases. */
    if (triangle_uv(p, a, b, c, float2(0,0), float2(1,0), float2(1,1), uv))
        return true;
    return triangle_uv(p, a, c, d, float2(0,0), float2(1,1), float2(0,1), uv);
}

bool line_hit(float2 p, float2 a, float2 b)
{
    float2 ab = b - a, ap = p - a;
    float l2 = dot(ab, ab);
    if (l2 < 0.5) return all(equal(p, a));
    float t = clamp(dot(ap, ab) / l2, 0.0, 1.0);
    float2 q = float2(a) + ab * t;
    /* Pixel-centre distance approximates the VDP1 integer DDA and keeps a
     * one-dot alpha_line one dot wide in both major-axis orientations. */
    return dot(float2(p) - q, float2(p) - q) <= 0.36;
}

uint texture_nearest(uint chr, uint tw, uint th, uint colr, uint pmod,
                     uint flip, float2 uv, out bool transparent)
{
    uint mode = (pmod >> 3) & 7u;
    bool spd = (pmod & 0x40u) != 0u;
    bool ecd = (pmod & 0x80u) != 0u;
    uint tx = min(uint(clamp(uv.x, 0.0, 0.999999) * float(tw)), tw - 1u);
    uint ty = min(uint(clamp(uv.y, 0.0, 0.999999) * float(th)), th - 1u);
    if ((flip & 1u) != 0u) tx = tw - 1u - tx;
    if ((flip & 2u) != 0u) ty = th - 1u - ty;
    if ((flip & (1u << 24u)) != 0u) tx = 0u;
    uint pos = ty * tw + tx;
    uint idx = 0u, value = 0u;
    transparent = false;

    if (mode <= 1u) {
        uint b = byte_at(chr + (pos >> 1));
        idx = ((tx & 1u) != 0u) ? (b & 15u) : (b >> 4);
        if ((!ecd && idx == 15u) || (!spd && idx == 0u)) {
            transparent = true; return 0u;
        }
        value = mode == 1u ? be16((colr << 3) + idx * 2u)
                           : ((colr & 0xfff0u) | idx);
    } else if (mode <= 4u) {
        const uint bankmask[3] = {0xffc0u, 0xff80u, 0xff00u};
        const uint idxmask[3]  = {0x003fu, 0x007fu, 0x00ffu};
        idx = byte_at(chr + pos);
        if ((!ecd && idx == 255u) || (!spd && idx == 0u)) {
            transparent = true; return 0u;
        }
        value = (colr & bankmask[mode - 2u]) | (idx & idxmask[mode - 2u]);
    } else {
        value = be16(chr + pos * 2u);
        if ((!ecd && value == 0x7fffu) || (!spd && (value & 0x8000u) == 0u)) {
            transparent = true; return 0u;
        }
    }
    return value;
}

float3 texture_rgb(uint value)
{
    return float3(value & 31u, (value >> 5) & 31u, (value >> 10) & 31u);
}

uint texture_colour(uint chr, uint tw, uint th, uint colr, uint pmod,
                    uint flip, float2 uv, out bool transparent)
{
    uint nearest = texture_nearest(chr, tw, th, colr, pmod, flip, uv, transparent);
    uint mode = (pmod >> 3) & 7u;
    /* Indexed framebuffer values carry VDP2 priority and colour-calculation
     * codes. Interpolate only actual RGB555 colours, including RGB CLUT
     * entries, and preserve nearest sampling across transparent boundaries. */
    if (regs[271] == 0u || transparent || (nearest & 0x8000u) == 0u ||
        (mode != 1u && mode < 5u) || tw == 0u || th == 0u)
        return nearest;
    float2 size = float2(tw, th);
    float2 texel = clamp(uv, float2(0.0,0.0), float2(1.0,1.0)) * size - 0.5;
    float2 first = floor(texel), weight = frac(texel);
    uint samples[4];
    for (uint i = 0u; i < 4u; ++i) {
        float2 at = clamp(first + float2(i & 1u, i >> 1u), float2(0.0,0.0), size - 1.0);
        bool empty;
        samples[i] = texture_nearest(chr, tw, th, colr, pmod, flip,
                                     (at + 0.5) / size, empty);
        if (empty || (samples[i] & 0x8000u) == 0u) return nearest;
    }
    float3 top = lerp(texture_rgb(samples[0]), texture_rgb(samples[1]), weight.x);
    float3 bottom = lerp(texture_rgb(samples[2]), texture_rgb(samples[3]), weight.x);
    uint3 rgb = uint3(clamp(floor(lerp(top, bottom, weight.y) + 0.5), 0.0, 31.0));
    return 0x8000u | rgb.r | (rgb.g << 5u) | (rgb.b << 10u);
}

uint gouraud(uint base, uint grda, float2 uv)
{
    if (grda == 0u) return base;
    uint g0 = be16(grda * 8u + 0u), g1 = be16(grda * 8u + 2u);
    uint g2 = be16(grda * 8u + 4u), g3 = be16(grda * 8u + 6u);
    int3 a = int3(int(g0 & 31u), int((g0 >> 5) & 31u), int((g0 >> 10) & 31u));
    int3 b = int3(int(g1 & 31u), int((g1 >> 5) & 31u), int((g1 >> 10) & 31u));
    int3 c = int3(int(g2 & 31u), int((g2 >> 5) & 31u), int((g2 >> 10) & 31u));
    int3 d = int3(int(g3 & 31u), int((g3 >> 5) & 31u), int((g3 >> 10) & 31u));
    float3 top = lerp(float3(a), float3(b), uv.x);
    float3 bot = lerp(float3(d), float3(c), uv.x);
    int3 shade = int3(lerp(top, bot, uv.y));
    int3 src = int3(int(base & 31u), int((base >> 5) & 31u), int((base >> 10) & 31u));
    int3 outc = clamp(src + shade - int3(16,16,16), int3(0,0,0), int3(31,31,31));
    return (base & 0x8000u) | uint(outc.r) | (uint(outc.g) << 5) | (uint(outc.b) << 10);
}

uint colour_calc(uint src, uint dst, uint pmod, out bool write_pixel)
{
    write_pixel = true;
    uint mode = pmod & 3u;
    if (mode == 0u) return src;
    if (mode == 1u) {
        if ((dst & 0x8000u) == 0u) { write_pixel = false; return dst; }
        return 0x8000u | ((dst & 31u) >> 1)
             | ((((dst >> 5) & 31u) >> 1) << 5)
             | ((((dst >> 10) & 31u) >> 1) << 10);
    }
    if (mode == 2u) {
        return (src & 0x8000u) | ((src & 31u) >> 1)
             | ((((src >> 5) & 31u) >> 1) << 5)
             | ((((src >> 10) & 31u) >> 1) << 10);
    }
    if ((dst & 0x8000u) == 0u) return src;
    uint r = ((src & 31u) + (dst & 31u)) >> 1;
    uint g = (((src >> 5) & 31u) + ((dst >> 5) & 31u)) >> 1;
    uint b = (((src >> 10) & 31u) + ((dst >> 10) & 31u)) >> 1;
    return 0x8000u | r | (g << 5) | (b << 10);
}

/* Shade the original fill colour from a lit top edge to a darker base.
 * Keep the game's hue and flash phase. Both packed RGB orders use the same
 * arithmetic, with five bits per channel on Saturn and eight on CPS-2. */
uint alpha_power_meter_shade(
    uint colour, uint bits,
    uint row, uint last_row)
{
    if (last_row == 0u) return colour;
    const uint mask = (1u << bits) - 1u;
    const uint highlight = 42u * (last_row - row) / last_row;
    const uint shade = 98u * row / last_row;
    uint result = 0u;
    for (uint shift = 0u; shift < 3u * bits; shift += bits) {
        const uint channel = (colour >> shift) & mask;
        const uint value =
            (channel * (255u - shade - highlight) + mask * highlight + 127u) / 255u;
        result |= value << shift;
    }
    return result;
}
// Alpha 3 MAX shades the live fill horizontally over its current length.
// The timer end is yellow on both sides. The outer end is green for P1
// and cyan for P2. The steps here are the displayed RGB555 colour bands.
uint alpha_max_yellow_fill(
    uint column, uint width, uint right_side)
{
    const uint yellow = 29u | (28u << 5u);
    if (column + 1u >= width)
        return 0x8000u | yellow;
    if (column == 0u)
        return 0x8000u | (right_side ? (26u << 5u) | (29u << 10u) : 30u << 5u);

    const uint red = (30u * (column + 1u) - 1u) / width;
    const uint middle = (30u * column + 15u) / width;
    const uint green = right_side
        ? 26u + (middle >= 14u ? 1u : 0u) + (middle >= 29u ? 1u : 0u)
        : 30u - (middle >= 1u ? 1u : 0u) - (middle >= 16u ? 1u : 0u);
    const uint blue = right_side ? 29u - (30u * column) / width : 0u;
    return 0x8000u | red | (green << 5u) | (blue << 10u);
}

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

[numthreads(8,8,1)]
void main(uint3 gl_GlobalInvocationID : SV_DispatchThreadID)
{
    uint2 up = gl_GlobalInvocationID.xy;
    uint scale = clamp(regs[270], 1u, 8u);
    uint stride = FB_W * scale, bank_pixels = FB_PIXELS * scale * scale;
    if (up.x >= stride || up.y >= FB_H * scale) return;
    uint2 logical = up / scale;
    int2 p = int2(logical);
    float2 samplep = float2(up) / float(scale);
    uint pix = up.y * stride + up.x, logical_pix = logical.y * FB_W + logical.x;
    uint c0 = fb[pix], c1 = fb[bank_pixels + pix];
    uint m0 = meshfb[pix], m1 = meshfb[bank_pixels + pix];
    uint tile = (logical.y >> 4) * 32u + (logical.x >> 4);
    uint first = tiles[tile * 2u], count = tiles[tile * 2u + 1u];

    for (uint ti = 0u; ti < count; ++ti) {
        uint oi = refs[first + ti];
        uint z = oi * OP_WORDS;
        uint kind = ops[z + 0u], target = ops[z + 1u] & 1u;
        uint dst = target == 0u ? c0 : c1;
        uint mdst = target == 0u ? m0 : m1;
        bool hit = false;
        uint src = 0u, pmod = ops[z + 14u];

        if (kind == 3u) {
            int x0 = int(ops[z + 2u]), y0 = int(ops[z + 3u]);
            int x1 = int(ops[z + 4u]), y1 = int(ops[z + 5u]);
            if (p.x >= x0 && p.x < x1 && p.y >= y0 && p.y <= y1) {
                dst = ops[z + 16u]; mdst = 0u; hit = true;
            }
        } else if (kind == 4u) {
            /* Memory-mapped VDP1 framebuffer write made by an SH-2 or SCU
             * DMA. The operation carries the original big-endian bus value
             * and remains ordered against draws/erases in this same stream. */
            uint off = ops[z + 10u] & 0x3ffffu;
            uint size = ops[z + 11u];
            uint value = ops[z + 16u];
            uint firstpix = off >> 1;
            uint lastpix = (off + size - 1u) >> 1;
            if (logical_pix >= firstpix && logical_pix <= lastpix) {
                for(uint lane=0u;lane<4u;++lane){
                    if(lane>=size)break;uint address=off+lane;
                    if((address>>1u)!=logical_pix)continue;
                    uint valueByte=(value>>(8u*(size-1u-lane)))&255u;
                    if((address&1u)==0u)dst=(dst&255u)|(valueByte<<8u);
                    else dst=(dst&65280u)|valueByte;
                }
                mdst = 0u;
                hit = true;
            }
        } else {
            uint flags = ops[z + 18u];
            bool interlaced = (flags & DRAW_DIE) != 0u;
            bool select_field = (flags & DRAW_FIELD_SELECT) != 0u;
            uint passes = interlaced && !select_field ? 2u : 1u;
            /* Each invocation owns a framebuffer pixel. Evaluate geometry,
             * clipping, mesh and materials at its original draw-space row.
             * Outside double-density mode both rows alias this memory pixel
             * and retain their successive colour-calculation operations. */
            for (uint alpha_pass = 0u; alpha_pass < passes; ++alpha_pass) {
                uint alpha_line = select_field ? uint((flags & DRAW_DIL) != 0u) : alpha_pass;
                int2 drawp = p;
                float2 drawsample = samplep;
                if (interlaced) {
                    drawp.y = p.y * 2 + int(alpha_line);
                    drawsample.y = samplep.y * 2.0 + float(alpha_line);
                }
                hit = false;
                int sysx = int(ops[z + 19u]), sysy = int(ops[z + 20u]);
                if (drawp.x < 0 || drawp.y < 0 || drawp.x > sysx || drawp.y > sysy) continue;
                if ((pmod & 0x400u) != 0u) {
                    bool outside = drawp.x < int(ops[z + 21u]) || drawp.y < int(ops[z + 22u]) ||
                                   drawp.x > int(ops[z + 23u]) || drawp.y > int(ops[z + 24u]);
                    if (outside != ((pmod & 0x200u) != 0u)) continue;
                }
                if (kind == 2u) {
                    hit = line_hit(drawsample, float2(int2(vertex_xy(z,2u))),
                                           float2(int2(vertex_xy(z,4u))));
                    src = ops[z + 13u];
                } else if (kind == 1u) {
                    float2 uv;
                    uint hud=(flags>>20u)&15u;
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
                        vertex_xy(z,8u), uv);
                    /* Only pixel-adjacent mesh seams receive conservative
                     * coverage. Silhouettes and ordinary guest draws keep their
                     * existing coverage. The pair was verified in both frames. */
                    if(!hit && (ops[z+18u]&0x78000000u)!=0u) {
                        for(uint edge=0u;edge<4u;edge++)if((ops[z+18u]&(1u<<(27u+edge)))!=0u) {
                            float2 a=vertex_xy(z,2u+edge*2u),b=vertex_xy(z,2u+((edge+1u)&3u)*2u);
                            float2 ab=b-a;float len=dot(ab,ab);
                            if(len<0.00001)continue;
                            float t=dot(drawsample-a,ab)/len;
                            if(t<0.0||t>1.0)continue;
                            float2 q=a+ab*t,d=drawsample-q;
                            if(dot(d,d)>0.25001)continue;
                            hit=quad_uv(q,vertex_xy(z,2u),vertex_xy(z,4u),vertex_xy(z,6u),vertex_xy(z,8u),uv);
                            if(hit)break;
                        }
                    }
                    if (hit) {
                        if (ops[z + 17u] != 0u) {
                            bool transparent;
                            src = texture_colour(ops[z+10u], ops[z+11u], ops[z+12u],
                                                 ops[z+13u], pmod, ops[z+18u], uv,
                                                 transparent);
                            if (transparent) hit = false;
                        } else src = ops[z + 16u];
                        if (hit && (flags & (1u << 26u)) != 0u)
                            src = shaded_yellow_fill(z,drawp.x);
                        else if (hit && (flags & (1u << 25u)) != 0u)
                            src = shaded_meter(z,src,drawp.y);
                        else if (hit && (pmod & 4u) != 0u)
                            src = gouraud(src, ops[z + 15u], uv);
                    }
                }
                if (hit) {
                    bool write_pixel;
                    src = colour_calc(src, dst, pmod, write_pixel);
                    if (write_pixel) {
                        bool mesh = (pmod & 0x100u) != 0u;
                        bool mesh_blend = regs[266] != 0u;
                        if (mesh && mesh_blend) {
                            mdst = src;
                        } else if (!mesh || ((drawp.x + drawp.y) & 1) == 0) {
                            /* Hardware mesh writes only one checkerboard phase.
                             * SATURN_MESHBLEND redirects full coverage to the
                             * auxiliary buffer for the optional smooth effect. */
                            dst = src;
                            mdst = 0u;
                        }
                    }
                }
            }
        }
        if (target == 0u) { c0 = dst; m0 = mdst; }
        else              { c1 = dst; m1 = mdst; }
    }

    fb[pix] = c0; fb[bank_pixels + pix] = c1;
    meshfb[pix] = m0; meshfb[bank_pixels + pix] = m1;
}
)ALPHA_SHADER";
inline constexpr char vdp2[]=R"ALPHA_SHADER(StructuredBuffer<uint> v2ram : register(t0);
StructuredBuffer<uint> cram : register(t1);
StructuredBuffer<uint> regs : register(t2);
StructuredBuffer<uint> fb : register(t3);
StructuredBuffer<uint> meshfb : register(t4);
RWTexture2D<float4> scanout : register(u0);
// Generated from the pinned SaturnRecomp GPU kernel; see generation manifest.
bool2 equal(float2 a,float2 b){return a==b;}
bool2 lessThan(float2 a,float2 b){return a<b;}

/* VDP2 has no native framebuffer. This shader samples Saturn VRAM/CRAM and
 * the Vulkan-owned VDP1 framebuffers, resolves per-dot priority, colour
 * calculation, windows, shadow and colour offset, and writes the scanout. */


static const uint V2MASK = 0x7ffffu;
static const uint FB_PIXELS = 512u * 256u;

static uint rotation_bank=0u;
uint vb(uint a) { a &= V2MASK;a+=rotation_bank*0x80000u; return (v2ram[a >> 2] >> ((a & 3u) * 8u)) & 255u; }
uint cb(uint a) { a &= 0xfffu;a+=rotation_bank*0x1000u; return (cram[a >> 2] >> ((a & 3u) * 8u)) & 255u; }
uint v16(uint a) { return (vb(a) << 8) | vb(a + 1u); }
uint v32(uint a) { return (vb(a)<<24) | (vb(a+1u)<<16) | (vb(a+2u)<<8) | vb(a+3u); }
uint vr(uint off) { return regs[(off >> 1)+(rotation_bank==1u?272u:rotation_bank==2u?528u:0u)] & 0xffffu; }

int sextract(uint v, uint lo, uint width)
{
    uint maskv = width == 32u ? 0xffffffffu : ((1u << width) - 1u);
    uint x = (v >> lo) & maskv;
    if ((x & (1u << (width - 1u))) != 0u) x |= ~maskv;
    return int(x);
}
int sext19(int v) { v &= 0x7ffff; return (v & 0x40000) != 0 ? v - 0x80000 : v; }

float3 rgb555(uint p)
{
    uint3 c=uint3(p&31u,(p>>5)&31u,(p>>10)&31u);
    return float3((c<<3)|(c>>2))/255.0;
}

uint cram_word16(uint index)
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

float3 blend(float3 top, float3 bottom, uint topw, bool add)
{
    if (add) return min(top + bottom, float3(1.0,1.0,1.0));
    float3 a=round(top*255.0),b=round(bottom*255.0);
    return (b+floor((a-b)*float(topw)/32.0))/255.0;
}

int3 colour_offset(int layer)
{
    uint en = vr(0x110), sl = vr(0x112);
    if (layer < 0 || layer > 6 || (en & (1u << uint(layer))) == 0u) return int3(0,0,0);
    uint base = (sl & (1u << uint(layer))) != 0u ? 0x11au : 0x114u;
    int3 c = int3(int(vr(base)&0x1ffu), int(vr(base+2u)&0x1ffu), int(vr(base+4u)&0x1ffu));
    if ((c.r & 0x100) != 0) c.r -= 0x200;
    if ((c.g & 0x100) != 0) c.g -= 0x200;
    if ((c.b & 0x100) != 0) c.b -= 0x200;
    return c;
}
float3 apply_offset(float3 c, int layer)
{
    return clamp(c + float3(colour_offset(layer)) / 255.0, float3(0,0,0), float3(1,1,1));
}

struct Dot { float3 c; int opaque; int sp; int code; int msb; int ccbit; };

uint vcell_scroll_y(int n, int basefx, int fracx)
{
    if (n < 0 || n > 1) return 0u;
    uint scr = vr(0x9a), mzctl = vr(0x22);
    if ((scr & (1u << uint(n * 8))) == 0u ||
        (mzctl & (1u << uint(n))) != 0u) return 0u;
    uint meta = regs[264 + n];
    int entry = (fracx >> 11) - (basefx >> 11);
    if ((meta & (1u << 21)) != 0u && entry > 0) --entry;
    if ((meta & (1u << 20)) != 0u) --entry;
    if (entry < 0) return 0u;
    uint addr = regs[262] + (meta & 0xfffffu) + uint(entry) * regs[263];
    return (v32(addr) >> 8) & 0x7ffffu;
}

uint plane_addr(uint v, int cellsz, bool one_word, uint planew, uint planeh)
{
    uint deca = planew + planeh - 2u, multi = planew * planeh;
    if (one_word) {
        if (cellsz == 1) return ((v & 0x3fu) >> deca) * (multi * 0x2000u);
        return (v >> deca) * (multi * 0x800u);
    }
    if (cellsz == 1) return ((v & 0x1fu) >> deca) * (multi * 0x4000u);
    return ((v & 0x7fu) >> deca) * (multi * 0x1000u);
}

// Shared scalar travel math for native adapters and generated GPU programs.
// All positions are pixels except scroll8/result, which retain eight fractional
// bits. Inputs here are the small original game-coordinate intervals.
int alpha_wide_clamp(int x,int lo,int hi){return x<lo?lo:x>hi?hi:x;}
int alpha_wide_min(int a,int b){return a<b?a:b;}
int alpha_wide_max(int a,int b){return a>b?a:b;}
int alpha_wide_background_x(int scroll8,int screenx,int origin,int width,int left,int right,int lo,int hi){
 int travel=alpha_wide_min(hi-lo,alpha_wide_max(0,right-left-width));
 int target=(lo+hi)/2-origin-travel/2;
 if(right-left>=width)target=alpha_wide_clamp(target,left,right-width-travel);
 else target=(left+right-width)/2;
 int amount=alpha_wide_clamp(scroll8-lo*256,0,alpha_wide_max(0,(hi-lo)*256));
 int mapped=target*256+(hi>lo?amount*travel/(hi-lo):0);
 return alpha_wide_clamp(mapped+(screenx+origin)*256,left*256,right*256-1);
}
// The same normalized camera progress for the main view, with symmetric
// rounding retained by the existing MAX adapter.
int alpha_wide_view_shift(int camera,int left,int right,int side){
 if(right-left<2*side||camera<left||camera>right)return 0;
 int span=right-left,numerator=(camera*2-left-right)*side;
 return numerator>=0?(numerator+span/2)/span:-((-numerator+span/2)/span);
}


static const uint SAGAT_BACKGROUND=2u;
static const uint BLANKA_BACKGROUNDS=4u;
static const uint CAVE_BACKGROUNDS=10u;
static const uint STAGE_SKY_GAPS=5u;
static const uint T_HAWK_CLOUDS=6u;
static const uint DHALSIM_TEMPLE=7u;
static const uint VEGA_FAR_PLANE=8u;
static const uint SODOM_DISTANT_DECORATION=9u;
static const int T_HAWK_CLOUD_STEP=227;
static const int DHALSIM_TEMPLE_STEP=214;
static const int VEGA_FAR_STEP=254;

int background_travel_y(int layer,int screeny)
{
    if(layer==2&&regs[256]==512u&&regs[793]==CAVE_BACKGROUNDS)
        return 192+(screeny-192)*238/256;
    if(layer==1&&regs[256]==512u&&regs[793]==T_HAWK_CLOUDS)
        return 160+(screeny-160)*T_HAWK_CLOUD_STEP/256;
    if(layer==2&&regs[256]==512u&&regs[793]==DHALSIM_TEMPLE)
        return 176+(screeny-176)*DHALSIM_TEMPLE_STEP/256;
    if(layer==1&&regs[256]==512u&&regs[793]==VEGA_FAR_PLANE)
        return 160+(screeny-160)*VEGA_FAR_STEP/256;
    return screeny;
}

int fitted_background_x(int layer,int scrollfx,int screenx,int step)
{
    uint slot=794u+uint(layer-1)*2u;
    int start=int(regs[slot]&65535u),end=int(regs[slot]>>16);
    int lo=int(regs[slot+1u]&65535u)*256,hi=int(regs[slot+1u]>>16)*256;
    int motion=clamp(scrollfx-lo,0,hi-lo)*(end-start)/max(1,hi-lo);
    return (start+motion)*256+(screenx+int(regs[784]))*step;
}

// A background camera has a smaller travel budget in the wider viewport.
// Fit its original scroll interval to that budget with one affine mapping.
// Player/world coordinates, vertical sampling and the interior dot stride stay
// unchanged. Finite distant layers have independent coverage budgets.
int background_travel_x(int n,int scrollfx,int screenx,int nativefx)
{
    if(regs[256]!=512u||n<1||n>3||regs[793]==STAGE_SKY_GAPS)return nativefx;
    if(n==1&&regs[793]==T_HAWK_CLOUDS)return fitted_background_x(n,scrollfx,screenx,T_HAWK_CLOUD_STEP);
    if(n==2&&regs[793]==DHALSIM_TEMPLE)return fitted_background_x(n,scrollfx,screenx,DHALSIM_TEMPLE_STEP);
    if(n==1&&regs[793]==VEGA_FAR_PLANE)return fitted_background_x(n,scrollfx,screenx,VEGA_FAR_STEP);
    if(n==3&&regs[793]==SODOM_DISTANT_DECORATION){
        int window_anchor=(int(vr(0x90)&0x7ffu)+int(regs[798]))*256;
        int parallax_limit=int(regs[799])*256;
        return window_anchor+clamp(scrollfx-window_anchor,-parallax_limit,parallax_limit)+screenx*256;
    }
    if(regs[793]==CAVE_BACKGROUNDS&&(n==1||n==2))
        return fitted_background_x(n,scrollfx,screenx,n==1?256:238);
    if(regs[793]==BLANKA_BACKGROUNDS&&(n==1||n==2))
        return fitted_background_x(n,scrollfx,screenx,256);
    if(regs[793]==SAGAT_BACKGROUND&&n==1&&(vr(0x9a)&2u)!=0u){
        // NBG1 ornaments are cut to the statue on NBG0. The first line's
        // NBG0 phase is the statue's horizontal position, above the floor.
        uint table=((vr(0xa0)&7u)<<17)|(((vr(0xa2)>>1)&0x7fffu)<<2);
        int scroll=int(((vr(0x70)&0x7ffu)<<8)|(vr(0x72)>>8));
        int statue=sext19(scroll+int((v32(table)>>8)&0x7ffffu));
        return statue+screenx*256;
    }
    uint art=regs[794u+uint(n-1)*2u];
    if(art==0u)return nativefx;
    uint limits=regs[795u+uint(n-1)*2u];
    int left=int(art&65535u),right=int(art>>16u);
    int lo=int(limits&65535u),hi=int(limits>>16u);
    if(n==2&&regs[793]==SAGAT_BACKGROUND){
        // The statue occludes the middle of this plane. Keep both visible
        // sides inside their painted sky and landscape at native dot scale.
        int width=int(regs[256]);
        int x=screenx+int(regs[784]);
        int start=x<width/2?left:right-width-(hi-lo);
        int motion=clamp(scrollfx-lo*256,0,(hi-lo)*256);
        return (start+x)*256+motion;
    }
    return alpha_wide_background_x(scrollfx,screenx,int(regs[784]),int(regs[256]),left,right,lo,hi);
}

Dot bitmap_dot(int n, int2 screen, uint ch, uint mpofn)
{
    Dot o; o.c=float3(0,0,0); o.opaque=0; o.sp=0; o.code=-1; o.msb=1; o.ccbit=0;
    bool transparent = ((vr(0x20) >> uint(8+n)) & 1u) == 0u;
    uint colours = (ch >> 4) & 7u;
    uint bmsz = (ch >> 2) & 3u;
    int bw = (bmsz & 2u) != 0u ? 1024 : 512;
    int bh = (bmsz & 1u) != 0u ? 512 : 256;
    int pitch = bw;
    uint base = ((mpofn >> uint(n*4)) & 7u) * 0x20000u;
    uint bmpna = vr(0x2c) >> uint(n*8);
    uint palbank = bmpna & 7u;
    o.sp = int((bmpna >> 5) & 1u);
    o.ccbit = int((bmpna >> 4) & 1u);
    uint caos = (vr(0xe4) >> uint(n*4)) & 7u;
    const uint scx[2] = {0x70,0x80}, scy[2] = {0x74,0x84};
    const uint zmx[2] = {0x78,0x88}, zmy[2] = {0x7c,0x8c};
    int fx = int(((vr(scx[n]) & 0x7ffu) << 8) | (vr(scx[n]+2u) >> 8));
    int fy = int(((vr(scy[n]) & 0x7ffu) << 8) | (vr(scy[n]+2u) >> 8));
    int zx = int(((vr(zmx[n]) & 7u) << 8) | (vr(zmx[n]+2u) >> 8));
    int zy = int(((vr(zmy[n]) & 7u) << 8) | (vr(zmy[n]+2u) >> 8));
    if (zx == 0) zx=256; if (zy == 0) zy=256;
    int base_fx=fx,base_fy=fy,step_x=zx;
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

    uint off, idx, p;
    if (colours==0u) {
        off=base+uint(y*pitch+x)/2u; uint b=vb(off); idx=(x&1)!=0?(b&15u):(b>>4);
        if(transparent&&idx==0u)return o; o.c=cram_colour((caos<<8)+(palbank<<8)+idx);o.msb=cram_msb((caos<<8)+(palbank<<8)+idx)?1:0; o.code=int((idx>>1)&7u);
    } else if(colours==1u) {
        idx=vb(base+uint(y*pitch+x)); if(transparent&&idx==0u)return o;
        o.c=cram_colour((caos<<8)+(palbank<<8)+idx);o.msb=cram_msb((caos<<8)+(palbank<<8)+idx)?1:0; o.code=int((idx>>1)&7u);
    } else if(colours==2u) {
        idx=v16(base+uint(y*pitch+x)*2u)&0x7ffu; if(transparent&&idx==0u)return o;
        o.c=cram_colour(idx);o.msb=cram_msb(idx)?1:0; o.code=int((idx>>1)&7u);
    } else if(colours==3u) {
        p=v16(base+uint(y*pitch+x)*2u); if(transparent&&(p&0x8000u)==0u)return o; o.c=rgb555(p);
    } else {
        off=base+uint(y*pitch+x)*4u; if(transparent&&(vb(off)&0x80u)==0u)return o;
        o.c=float3(float(vb(off+3u)),float(vb(off+2u)),float(vb(off+1u)))/255.0;
    }
    o.opaque=1; return o;
}

Dot cell_dot(int n, bool rotation, int2 screen)
{
    Dot o; o.c=float3(0,0,0); o.opaque=0; o.sp=0; o.code=-1; o.msb=1; o.ccbit=0;
    uint bgon=vr(0x20), chctla=vr(0x28), chctlb=vr(0x2a), mpofn=vr(0x3c);
    bool transparent=((bgon>>uint(8+(rotation?4:n)))&1u)==0u;
    uint ch = rotation ? chctlb : (n<2 ? (chctla>>uint(n*8)) : (chctlb>>uint((n-2)*4)));
    uint colours=rotation?((chctlb>>12)&7u):(n<2?((ch>>4)&7u):((ch>>1)&1u));
    /* R0CHSZ is CHCTLB bit 8. Bit 0 belongs to NBG2; using it for RBG0
     * changes the page/pattern geometry and sends rotation cells into the
     * wrong parts of VRAM. */
    int cellsz=rotation?(((ch>>8)&1u)!=0u?2:1):((ch&1u)!=0u?2:1);
    uint pnc=rotation?vr(0x38):vr(0x30u+uint(n*2));
    uint caos=rotation?(vr(0xe6)&7u):((vr(0xe4)>>uint(n*4))&7u);
    uint plsz=(vr(0x3a)>>uint(rotation?8:n*2))&3u;
    int grid=rotation?4:2;
    int scrollfx=0, scrollfy=0, zoomx=256, zoomy=256;
    if(!rotation){
        const uint sxr[4]={0x70,0x80,0x90,0x94}, syr[4]={0x74,0x84,0x92,0x96};
        if(n<2){
            const uint zxr[2]={0x78,0x88}, zyr[2]={0x7c,0x8c};
            scrollfx=int(((vr(sxr[n])&0x7ffu)<<8)|(vr(sxr[n]+2u)>>8));
            scrollfy=int(((vr(syr[n])&0x7ffu)<<8)|(vr(syr[n]+2u)>>8));
            zoomx=int(((vr(zxr[n])&7u)<<8)|(vr(zxr[n]+2u)>>8));
            zoomy=int(((vr(zyr[n])&7u)<<8)|(vr(zyr[n]+2u)>>8));
            if(zoomx==0)zoomx=256;if(zoomy==0)zoomy=256;
        }else{scrollfx=int(vr(sxr[n])&0x7ffu)<<8;scrollfy=int(vr(syr[n])&0x7ffu)<<8;}
    }
    bool lineScrolled=false;
    if(!rotation && n<2){
        uint scr=vr(0x9a),sh=uint(n*8);
        bool lscx=(scr&(1u<<(sh+1u)))!=0u,lscy=(scr&(1u<<(sh+2u)))!=0u;
        bool lzmx=(scr&(1u<<(sh+3u)))!=0u;
        uint lss=(scr>>(sh+4u))&3u;
        if(lscx||lscy||lzmx){
            uint u=vr(0xa0u+uint(n*4)),l=vr(0xa2u+uint(n*4));
            uint addr=((u&7u)<<17)|(((l>>1)&0x7fffu)<<2);
            uint stride=(lscx?4u:0u)+(lscy?4u:0u)+(lzmx?4u:0u);
            addr+=(uint(screen.y)>>lss)*stride;
            int lx=0,ly=screen.y<<8,lz=zoomx;
            if(lscx){lx=int((v32(addr)>>8)&0x7ffffu);addr+=4u;}
            if(lscy){ly=int((v32(addr)>>8)&0x7ffffu);addr+=4u;}
            if(lzmx){lz=int((v32(addr)>>8)&0x7ffu);if(lz==0)lz=256;}
            scrollfx=sext19(scrollfx+lx);scrollfy=sext19(scrollfy+ly);zoomx=lz;
            lineScrolled=true;
        }
    }
    bool one=(pnc&0x8000u)!=0u, aux=(pnc&0x4000u)!=0u;
    uint supp=pnc&0x3ffu, cshift=cellsz==2?1u:0u, patsh=3u+cshift;
    uint patmask=(1u<<patsh)-1u, pppsh=6u-cshift;
    uint pw=(plsz==1u||plsz==3u)?2u:1u, ph=plsz==3u?2u:1u;
    uint pwsh=9u+(pw==2u?1u:0u), phsh=9u+(ph==2u?1u:0u);
    uint pwmask=(1u<<pwsh)-1u, phmask=(1u<<phsh)-1u;
    uint spanwmask=(uint(grid)<<pwsh)-1u, spanhmask=(uint(grid)<<phsh)-1u;
    int fracx=scrollfx+screen.x*zoomx;
    if(!rotation&&zoomx==256)fracx=background_travel_x(n,scrollfx,screen.x,fracx);
    int sourcex=fracx>>8;
    int sourcey=(scrollfy+int(vcell_scroll_y(n,scrollfx,fracx))+(lineScrolled?0:screen.y*zoomy))>>8;
    bool overPattern=false;
    if(rotation){
        uint over=(vr(0x3a)>>10)&3u;
        int maxx=int(spanwmask+1u),maxy=int(spanhmask+1u);
        if(over==3u){maxx=512;maxy=512;}
        if(sourcex<0||sourcey<0||sourcex>=maxx||sourcey>=maxy){
            if(over==1u)overPattern=true;
            else if(over!=0u)return o;
        }
    }
    uint px=uint(sourcex)&(overPattern?7u:spanwmask);
    uint py=uint(sourcey)&(overPattern?7u:spanhmask);
    uint pnaddr=0u;
    if(!overPattern){
        uint plane=(py>>phsh)*uint(grid)+(px>>pwsh); plane=min(plane,15u);
        uint inx=px&pwmask, iny=py&phmask;
        uint pagev;
        if(rotation){uint mr=vr(0x50u+(plane>>1)*2u);pagev=((plane&1u)!=0u?mr>>8:mr)&0x3fu;pagev|=(vr(0x3e)&7u)<<6;}
        else{uint ab=vr(0x40u+uint(n*4)),cd=vr(0x42u+uint(n*4));uint rr=plane<2u?ab:cd;pagev=((plane&1u)!=0u?rr>>8:rr)&0x3fu;pagev|=((mpofn>>uint(n*4))&7u)<<6;}
        uint pagebase=plane_addr(pagev,cellsz,one,pw,ph);
        uint pagestep=(one?0x2000u:0x4000u)>>(cshift*2u);
        pnaddr=pagebase+(((iny>>9)<<(pw==2u?1u:0u))+(inx>>9))*pagestep;
        px=inx&511u;py=iny&511u;
        pnaddr+=(((py>>patsh)<<pppsh)+(px>>patsh))*(one?2u:4u);
    }
    uint t1=overPattern?vr(0xb8):v16(pnaddr), charnum, pal, flip=0u;
    o.sp=int((supp>>9)&1u);o.ccbit=int((supp>>8)&1u);
    if(one||overPattern){
        pal=colours==0u?(((t1&0xf000u)>>8)|((supp&0xe0u)<<3)):((t1&0x7000u)>>4);
        if(!aux){flip=(t1&0xc00u)>>10;charnum=cellsz==1?((t1&0x3ffu)|((supp&0x1fu)<<10)):(((t1&0x3ffu)<<2)|(supp&3u)|((supp&0x1cu)<<10));}
        else{charnum=cellsz==1?((t1&0xfffu)|((supp&0x1cu)<<10)):(((t1&0xfffu)<<2)|(supp&3u)|((supp&0x10u)<<10));}
    }else{uint t2=v16(pnaddr+2u);charnum=t2&0x7fffu;flip=(t1>>14)&3u;o.sp=int((t1>>13)&1u);o.ccbit=int((t1>>12)&1u);pal=colours==0u?((t1&0x7fu)<<4):((t1&0x70u)<<4);}
    uint ca=charnum*0x20u;int cx=int(px&patmask),cy=int(py&patmask);
    if((flip&1u)!=0u)cx=int(patmask)-cx;if((flip&2u)!=0u)cy=int(patmask)-cy;
    uint sub=uint((cy>>3)<<int(cshift))+uint(cx>>3);
    uint cellbytes=colours==0u?0x20u:colours==1u?0x40u:colours<=3u?0x80u:0x100u;
    uint addr,idx,p;
    if(colours==0u){addr=ca+sub*cellbytes+uint(cy&7)*4u+uint((cx&7)>>1);uint b=vb(addr);idx=(cx&1)!=0?(b&15u):(b>>4);if(transparent&&idx==0u)return o;o.c=cram_colour((caos<<8)+pal+idx);o.msb=cram_msb((caos<<8)+pal+idx)?1:0;o.code=int((idx>>1)&7u);}
    else if(colours==1u){addr=ca+sub*cellbytes+uint(cy&7)*8u+uint(cx&7);idx=vb(addr);if(transparent&&idx==0u)return o;o.c=cram_colour((caos<<8)+pal+idx);o.msb=cram_msb((caos<<8)+pal+idx)?1:0;o.code=int((idx>>1)&7u);}
    else if(colours==2u){addr=ca+sub*cellbytes+uint(cy&7)*16u+uint(cx&7)*2u;idx=v16(addr)&0x7ffu;if(transparent&&idx==0u)return o;o.c=cram_colour(idx);o.msb=cram_msb(idx)?1:0;o.code=int((idx>>1)&7u);}
    else if(colours==3u){addr=ca+sub*cellbytes+uint(cy&7)*16u+uint(cx&7)*2u;p=v16(addr);if(transparent&&(p&0x8000u)==0u)return o;o.c=rgb555(p);}
    else{addr=ca+sub*cellbytes+uint(cy&7)*32u+uint(cx&7)*4u;if(transparent&&(vb(addr)&0x80u)==0u)return o;o.c=float3(float(vb(addr+3u)),float(vb(addr+2u)),float(vb(addr+1u)))/255.0;}
    o.opaque=1;return o;
}

// SFCCMD selects whether this particular background dot participates in CC.
bool dot_color_calc(int n, Dot d)
{
    if((vr(0xec)&(1u<<uint(n)))==0u)return false;
    uint mode=(vr(0xee)>>uint(n*2))&3u;
    uint bank=(vr(0x24)>>uint(n))&1u;
    bool code=d.code<0 || ((vr(0x26)>>(bank*8u+uint(d.code)))&1u)!=0u;
    return mode==0u || (mode==1u&&d.ccbit!=0) ||
           (mode==2u&&d.ccbit!=0&&code) || (mode==3u&&d.msb!=0);
}

bool in_window(int x,int y,int which)
{
    y-=int(regs[785]);
    uint base=which==0?0xc0u:0xc8u,lwt=which==0?0xd8u:0xdcu;
    int sy=sextract(vr(base+2u),0,16),ey=sextract(vr(base+6u),0,16);
    if(y<sy||y>ey)return false;
    int sx=sextract(vr(base),0,16),ex=sextract(vr(base+4u),0,16);
    if((vr(lwt)&0x8000u)!=0u){uint a=((vr(lwt)&7u)<<17)|((vr(lwt+2u)&0xfffeu)<<1);a+=uint(y)*4u;sx=sextract(v16(a),0,16);ex=sextract(v16(a+2u),0,16);}
    if((vr(0)&3u)<2u){sx>>=1;ex>>=1;}
    if(sx==0&&ex>=int(regs[786])-1){sx=0;ex=int(regs[256])-1;}
    else {sx+=int(regs[784]);ex+=int(regs[784]);}
    return x>=sx&&x<=ex;
}

bool suppressed(uint wb,int x,int y,bool spwin,bool allowsp)
{
    bool en0=(wb&2u)!=0u,en1=(wb&8u)!=0u,ens=allowsp&&(wb&0x20u)!=0u;
    if(!en0&&!en1&&!ens)return false;
    bool andm=(wb&0x80u)!=0u,v=andm;
    if(en0){bool q=in_window(x,y,0)!=((wb&1u)!=0u);v=andm?(v&&q):(v||q);}
    if(en1){bool q=in_window(x,y,1)!=((wb&4u)!=0u);v=andm?(v&&q):(v||q);}
    if(ens){bool q=spwin!=((wb&0x10u)!=0u);v=andm?(v&&q):(v||q);}
    return v;
}

float2 rotate_coord_at(int2 p,float2 fraction,bool previous,out bool visible)
{
    rotation_bank=previous?1u:(regs[268]!=0u?2u:0u);
    visible=true;
    /* RBG parameters and coefficient addresses advance at native H-counter
     * and field-alpha_line rates. High-resolution/interlaced output duplicates
     * their samples; it must not run the rotation transform twice as fast. */
    uint tvmd=vr(0x00u);
    float2 sample_position=float2(p)+fraction;
    if((tvmd&2u)!=0u)p.x>>=1;
    if((tvmd&0xc0u)==0xc0u)p.y>>=1;
    /* At native resolution keep the exact duplicated counter samples. At
     * higher render scales evaluate the plane between those native samples;
     * table/visibility fetches still use the hardware's integer counters. */
    if(regs[269]>1u) {
        if((tvmd&2u)!=0u)sample_position.x*=0.5;
        if((tvmd&0xc0u)==0xc0u)sample_position.y*=0.5;
    } else sample_position=float2(p);
    uint base=((((vr(0xbc)&7u)<<16)|vr(0xbe))*2u)&0xfff7cu;
    float Xst=float(sextract(v32(base+0x00u),6,23)),Yst=float(sextract(v32(base+0x04u),6,23)),Zst=float(sextract(v32(base+0x08u),6,23));
    float dXst=float(sextract(v32(base+0x0cu),6,13)),dYst=float(sextract(v32(base+0x10u),6,13));
    float dX=float(sextract(v32(base+0x14u),6,13)),dY=float(sextract(v32(base+0x18u),6,13));
    float A=float(sextract(v32(base+0x1cu),6,14)),B=float(sextract(v32(base+0x20u),6,14)),C=float(sextract(v32(base+0x24u),6,14));
    float D=float(sextract(v32(base+0x28u),6,14)),E=float(sextract(v32(base+0x2cu),6,14)),F=float(sextract(v32(base+0x30u),6,14));
    uint pp=v32(base+0x34u);float Px=float(sextract(pp>>16,0,14)),Py=float(sextract(pp,0,14));
    float Pz=float(sextract(v32(base+0x38u)>>16,0,14));
    float Cx=float(sextract(v32(base+0x3cu)>>16,0,14)),Cy=float(sextract(v32(base+0x3eu)>>16,0,14)),Cz=float(sextract(v32(base+0x40u)>>16,0,14));
    float Mx=float(sextract(v32(base+0x44u),6,24)),My=float(sextract(v32(base+0x48u),6,24));
    float kx=float(sextract(v32(base+0x4cu),0,24)),ky=float(sextract(v32(base+0x50u),0,24));
    float Xp=A*(Px-Cx)+B*(Py-Cy)+C*(Pz-Cz)+Cx*1024.0+Mx;
    float Yp=D*(Px-Cx)+E*(Py-Cy)+F*(Pz-Cz)+Cy*1024.0+My;
    uint kt=vr(0xb4),ramctl=vr(0x0e);
    if((kt&1u)!=0u){
        bool word=(kt&2u)!=0u,cramCoeff=(ramctl&0x8000u)!=0u;
        uint mode=(kt>>2)&3u;
        bool perDot=cramCoeff;
        for(uint bank=0u;bank<4u;bank++){
            if((bank&1u)!=0u&&(ramctl&(1u<<(8u+bank/2u)))==0u)continue;
            if(((ramctl>>(bank*2u))&3u)==1u)perDot=true;
        }
        uint ka=(v32(base+0x54u)>>6)+((vr(0xb6)&7u)<<26)
               +uint(sextract(v32(base+0x58u),6,20)*p.y);
        int dk=sextract(v32(base+0x5cu),6,20);
        int px=perDot?p.x:0;
        uint data=word?0x8000u:0x80000000u;
        /* An unavailable per-dot fetch retains the preceding coefficient. */
        for(int q=px;q>=min(px,0);q--){
            uint addr=((ka+uint(dk*q))>>10)<<(word?1u:2u);
            if(perDot&&!cramCoeff){
                uint bank=(addr>>17)&3u;
                if((ramctl&(1u<<(8u+bank/2u)))==0u)bank&=~1u;
                if(((ramctl>>(bank*2u))&3u)!=1u)continue;
            }
            if(cramCoeff){
                addr=(addr|0x800u)&0xfffu;
                data=(cb(addr)<<8)|cb(addr+1u);
                if(!word)data=(data<<16)|(cb(addr+2u)<<8)|cb(addr+3u);
            }else data=word?v16(addr):v32(addr);
            break;
        }
        visible=(data&(word?0x8000u:0x80000000u))==0u;
        float coeff=float(sextract(data,0,word?15:24));
        coeff*=mode==3u?(word?16384.0:256.0):(word?64.0:1.0);
        if(mode==0u||mode==1u)kx=coeff;
        if(mode==0u||mode==2u)ky=coeff;
        if(mode==3u)Xp=coeff*4.0;
    }
    float xs=Xst+dXst*sample_position.y,ys=Yst+dYst*sample_position.y;
    float rx=(A*(xs-Px*1024.0)+B*(ys-Py*1024.0)+C*(Zst-Pz*1024.0))/1024.0;
    float ry=(D*(xs-Px*1024.0)+E*(ys-Py*1024.0)+F*(Zst-Pz*1024.0))/1024.0;
    float ix=(A*dX+B*dY)/1024.0,iy=(D*dX+E*dY)/1024.0;
    rotation_bank=0u;
    return float2(((kx*(rx+ix*sample_position.x)/65536.0)+Xp)/1024.0,((ky*(ry+iy*sample_position.x)/65536.0)+Yp)/1024.0);
}

/* Interpolate the inverse screen-to-plane mapping using each field's own
 * coefficient table. Never interpolate alpha_texture data, palette entries or
 * visibility bits. Discontinuous mappings keep the current field. */
int2 rotate_coord(float2 samplep,out bool visible) {
    int2 p=int2(samplep);float2 fraction=samplep-float2(p);
    float2 current=rotate_coord_at(p,fraction,false,visible);
    if(regs[268]!=0u && visible) {
        bool oldVisible;float2 old=rotate_coord_at(p,fraction,true,oldVisible);
        if(oldVisible && all(lessThan(abs(current-old),float2(256.0,256.0))))
            current=lerp(old,current,clamp(asfloat(regs[267]),0.0,1.0));
    }
    return int2(current);
}

// Extend the local sky palette with a small RGB555 pattern in empty columns.
float3 stage_sky_gap(int2 sourcep, float3 backdrop)
{
    int width=int(regs[786]);
    if(sourcep.y<0||sourcep.y>=180||(sourcep.x>=0&&sourcep.x<width))return backdrop;
    if((vr(0x20)&4u)==0u||(regs[260]&4u)==0u)return backdrop;
    int scroll=int(vr(0x90)&0x7ffu);
    int left=int(regs[796]&65535u),right=int(regs[796]>>16);
    int direction=sourcep.x<0?1:-1;
    int edge=sourcep.x<0?left:right-1;
    int x=sourcep.x+scroll;
    for(int tile=1;tile<=8;++tile){
        Dot anchor=cell_dot(2,false,int2(edge+direction*tile*8-scroll,sourcep.y));
        if(anchor.opaque==0||(anchor.c.r+anchor.c.g+anchor.c.b)==0.0)continue;
        int phase=((x^(sourcep.y*3))&3);
        int shade=phase==0?-1:phase==3?1:0;
        float3 rgb=round(anchor.c*31.0);
        uint red=uint(clamp(int(rgb.r)+shade,0,31));
        uint green=uint(clamp(int(rgb.g)+shade,0,31));
        uint blue=uint(clamp(int(rgb.b)+shade,0,31));
        return rgb555(red|(green<<5u)|(blue<<10u));
    }
    return backdrop;
}

void push_layer(int layer,int pri,float3 col,
                inout uint k0,inout int l0,inout float3 c0,
                inout uint k1,inout int l1,inout float3 c1,
                inout uint k2,inout int l2,inout float3 c2)
{
    const uint ym[7]={2,3,4,5,1,6,0};uint k=(uint(pri)<<3)|(ym[layer]^7u);
    if(k>k0){k2=k1;l2=l1;c2=c1;k1=k0;l1=l0;c1=c0;k0=k;l0=layer;c0=col;}
    else if(k>k1){k2=k1;l2=l1;c2=c1;k1=k;l1=layer;c1=col;}
    else if(k>k2){k2=k;l2=layer;c2=col;}
}

[numthreads(8,8,1)]
void main(uint3 gl_GlobalInvocationID : SV_DispatchThreadID)
{
    int2 up=int2(gl_GlobalInvocationID.xy);int W=int(regs[256]),H=int(regs[257]);
    uint scale=clamp(regs[269],1u,8u),v1scale=clamp(regs[270],1u,8u);
    if(up.x>=W*int(scale)||up.y>=H*int(scale))return;
    int2 p=up/int(scale);int2 sourcep=p-int2(regs[784],regs[785]);
    float2 sample_position=float2(up)/float(scale)-float2(int2(regs[784],regs[785]));
    bool titleOutside=regs[789]==1u&&(sourcep.x<0||sourcep.x>=int(regs[786]));
    bool kanjiScene=regs[791]!=0u;
    bool kanjiOutside=kanjiScene&&(sourcep.x<0||sourcep.x>=int(regs[786]));
    if((vr(0)&0x8000u)==0u){scanout[up]=float4(0,0,0,1);return;}
    uint v1stride=512u*v1scale,v1pixels=FB_PIXELS*v1scale*v1scale;
    if(regs[261]!=0u){
        uint2 samplev=uint2(up)*v1scale/scale;
        uint sx=W>512?samplev.x>>1:samplev.x,sy=samplev.y,display=regs[258]&1u;
        uint raw=(sx<v1stride&&sy<256u*v1scale)?fb[display*v1pixels+sy*v1stride+sx]:0u;
        scanout[up]=float4(rgb555(raw),1.0);return;
    }
    uint bka=((((vr(0xac)&7u)<<16)|vr(0xae))*2u)+((vr(0xac)&0x8000u)!=0u?uint(sourcep.y)*2u:0u);
    float3 back=rgb555(v16(bka));uint k0=1u,lmask=regs[260];int l0=5,l1=5,l2=5;float3 c0=back,c1=back,c2=back;uint k1=1u,k2=1u;
    uint sptype=vr(0xe0)&15u;bool spclmd=(vr(0xe0)&0x20u)!=0u;uint display=regs[258]&1u;
    uint2 samplev=uint2(up)*v1scale/scale;
    uint spx=W>512?samplev.x>>1:samplev.x;
    uint spy=samplev.y>>(((vr(0)&0xc0u)==0xc0u)?1u:0u);
    uint fi=display*v1pixels+spy*v1stride+spx;
    uint sp=(spx<v1stride&&spy<256u*v1scale)?fb[fi]:0u,mp=(spx<v1stride&&spy<256u*v1scale)?meshfb[fi]:0u;
    if(titleOutside||kanjiOutside){sp=0u;mp=0u;}
    const uint cmask[16]={0x7ff,0x7ff,0x7ff,0x7ff,0x3ff,0x7ff,0x3ff,0x1ff,0x7f,0x3f,0x3f,0x3f,0xff,0xff,0xff,0xff};
    const int pshift[16]={14,13,14,13,13,12,12,12,7,7,6,-1,7,7,6,-1};
    const uint pbits[16]={2,3,1,2,2,3,3,3,1,1,2,0,1,1,2,0};
    const int cshift[16]={11,11,11,11,10,11,10,9,-1,6,-1,6,-1,6,-1,6};
    const uint cbits[16]={3,2,3,2,3,1,2,3,0,1,0,2,0,1,0,2};
    uint cd=sp&cmask[sptype];bool sprgb=spclmd&&(sp&0x8000u)!=0u;
    /* Direct-RGB pixels do not carry sprite-type priority/ratio fields. The
     * hardware (and software oracle) uses table slot zero; interpreting RGB
     * bits 14.. as an index commonly selected a zero priority and discarded
     * the complete VDP1/3D layer. */
    uint pi=sprgb?0u:(pshift[sptype]>=0?((sp>>uint(pshift[sptype]))&((1u<<pbits[sptype])-1u)):0u);
    uint ri=sprgb?0u:(cshift[sptype]>=0?((sp>>uint(cshift[sptype]))&((1u<<cbits[sptype])-1u)):0u);
    bool sw=!sprgb&&sptype>=2u&&sptype<=7u&&(sp&0x8000u)!=0u;
    bool useSpriteWindow=(vr(0xe0)&0x10u)!=0u;
    bool normalShadow=!sprgb&&(sp&0x7fffu)!=0u&&cd==cmask[sptype]-1u;
    bool spnormal=sp!=0u&&(sprgb
        ? (sptype>=8u?(sp&255u)!=0u:sptype>=2u&&useSpriteWindow?(sp&0x7fffu)!=0u:true)
        : (sp&0x7fffu)!=0u&&!normalShadow);
    float3 spcol=sprgb?rgb555(sp):cram_colour(((vr(0xe6)>>4)&7u)*256u+cd);
    uint prword=vr(0xf0u+(pi>>1)*2u),sppri=((pi&1u)!=0u?prword>>8:prword)&7u;
    bool spwin=(vr(0xe0)&0x10u)!=0u&&sw;
    uint bgon=vr(0x20),prina=vr(0xf8),prinb=vr(0xfa);
    bool dotcc[7];for(int q=0;q<7;q++)dotcc[q]=(vr(0xec)&(1u<<uint(q)))!=0u;
    uint mzctl=vr(0x22);
    int mzw=int(((mzctl>>8)&15u)+1u),mzh=int(((mzctl>>12)&15u)+1u);
    for(int n=0;n<4;n++){
        if((titleOutside||kanjiScene)&&n!=1)continue;
        int pri=n<2?int((prina>>uint(n*8))&7u):int((prinb>>uint((n-2)*8))&7u);
        if((bgon&(1u<<uint(n)))==0u||pri==0||(lmask&(1u<<uint(n)))==0u)continue;
        uint wb=n<2?(vr(0xd0)>>uint(n*8)):(vr(0xd2)>>uint((n-2)*8));if(suppressed(wb,p.x,p.y,spwin,true))continue;
        int2 samplep=sourcep;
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
                         28+(p.y*3)/4-int(regs[785]));
        if((mzctl&(1u<<uint(n)))!=0u)samplep-=int2(((samplep.x%mzw)+mzw)%mzw,((samplep.y%mzh)+mzh)%mzh);
        uint ch=n<2?(vr(0x28)>>uint(n*8)):(vr(0x2a)>>uint((n-2)*4));Dot d;if(n<2&&(ch&2u)!=0u)d=bitmap_dot(n,samplep,ch,vr(0x3c));else d=cell_dot(n,false,samplep);
        if(d.opaque!=0){dotcc[n]=dot_color_calc(n,d);uint mode=(vr(0xea)>>uint(n*2))&3u;if(mode==1u)pri=(pri&~1)|d.sp;else if(mode==2u&&d.sp!=0&&d.code>=0){uint bank=(vr(0x24)>>uint(n))&1u;pri=(pri&~1)|int((vr(0x26)>>(bank*8u+uint(d.code)))&1u);}push_layer(n,pri,d.c,k0,l0,c0,k1,l1,c1,k2,l2,c2);}
    }
    int rpri=int(vr(0xfc)&7u);if((bgon&0x10u)!=0u&&rpri!=0&&(lmask&0x10u)!=0u&&((vr(0x2a)&0x200u)==0u)){
        uint wb=vr(0xd4)&0xffu;if(!suppressed(wb,p.x,p.y,spwin,true)){float2 samplep=sample_position;if((mzctl&0x10u)!=0u)samplep=float2(sourcep-int2(((sourcep.x%mzw)+mzw)%mzw,((sourcep.y%mzh)+mzh)%mzh));bool visible;int2 rp=rotate_coord(samplep,visible);if(visible){Dot d=cell_dot(4,true,rp);if(d.opaque!=0){dotcc[4]=dot_color_calc(4,d);push_layer(4,rpri,d.c,k0,l0,c0,k1,l1,c1,k2,l2,c2);}}}
    }
    bool sprite_masked=suppressed(vr(0xd4)>>8,p.x,p.y,false,false);
    bool sp_pushed=false;if((lmask&0x20u)!=0u&&spnormal&&sppri!=0u&&!spwin&&!sprite_masked){push_layer(6,int(sppri),spcol,k0,l0,c0,k1,l1,c1,k2,l2,c2);sp_pushed=true;}
    uint ccctl=vr(0xec);bool ccen=dotcc[l0];float3 colour=c0;
    uint ccwb=vr(0xd6)>>8;if(ccen&&!suppressed(ccwb,p.x,p.y,spwin,true)){
        uint ratios[7]={vr(0x108)&31u,(vr(0x108)>>8)&31u,vr(0x10a)&31u,(vr(0x10a)>>8)&31u,vr(0x10c)&31u,0u,vr(0x100)&31u};
        uint use=(ccctl&0x200u)!=0u?uint(l1):uint(l0),tw=31u-ratios[use];if(l0==6)tw=31u-((vr(0x100u+(ri>>1)*2u)>>((ri&1u)*8u))&31u);
        bool ok=true;if(l0==6){uint cond=(vr(0xe0)>>12)&3u,nv=(vr(0xe0)>>8)&7u;ok=cond==0u?sppri<=nv:cond==1u?sppri==nv:cond==2u?sppri>=nv:(sprgb||cram_msb(((vr(0xe6)>>4)&7u)*256u+cd));}
        if(ok){
            /* EXCCEN extends colour calculation through the next layer.
             * Sonic R enables this (CCCTL=0x047C) for its water/shoreline:
             * first combine layers 1 and 2 equally, then apply layer 0's
             * normal ratio against that result. */
            float3 under=c1;
            if((ccctl&0x400u)!=0u&&dotcc[l1])
                under=blend(c1,c2,16u,false);
            if(l0!=5&&(vr(0xe8)&(1u<<uint(l0)))!=0u){
                uint la=(((vr(0xa8)&7u)<<16)|vr(0xaa))*2u;
                if((vr(0xa8)&0x8000u)!=0u)la+=uint(sourcep.y)*2u;
                float3 lc=cram_colour(v16(la)&0x7ffu);
                under=(ccctl&0x420u)==0x420u?blend(under,lc,16u,false):lc;
                if((ccctl&0x200u)!=0u)tw=31u-(vr(0x10e)&31u);
            }
            colour=blend(c0,under,tw,(ccctl&0x100u)!=0u);
        }
    }
    if((lmask&0x20u)!=0u&&sppri>=((k0>>3u)&7u)&&
       (normalShadow||(!useSpriteWindow&&sw))){
        bool accepts=l0==6?sw:(vr(0xe2)&(1u<<uint(l0)))!=0u;
        if(accepts)colour=floor(round(colour*255.0)*0.5)/255.0;
    }
    colour=apply_offset(colour,l0);
    if(mp!=0u){float3 mc=(spclmd&&(mp&0x8000u)!=0u)?rgb555(mp):cram_colour(((vr(0xe6)>>4)&7u)*256u+(mp&cmask[sptype]));colour=blend(mc,colour,16u,false);}
    if(W==512&&regs[793]==STAGE_SKY_GAPS&&l0==5&&(colour.r+colour.g+colour.b)==0.0){
        colour=stage_sky_gap(sourcep,colour);
    }
    scanout[up]=float4(colour,1.0);
}
)ALPHA_SHADER";
inline constexpr char presentation[]=R"ALPHA_SHADER(// Final Windows GPU filtering and scaling. Indexed game textures remain nearest.
Texture2D<float4> sourceImage : register(t0);
SamplerState linearSampler : register(s0);
RWTexture2D<float4> outputImage : register(u0);
cbuffer Settings : register(b0){uint2 sourceSize;uint2 outputSize;uint filterFlags;uint integerFactor;uint2 reserved;};
uint2 contentOrigin(){return uint2(reserved.x&65535u,reserved.x>>16u);}
uint2 contentSize(){uint2 size=uint2(reserved.y&65535u,reserved.y>>16u);return uint2(size.x!=0u?size.x:sourceSize.x,size.y!=0u?size.y:sourceSize.y);}
float4 fetch(int2 p){p=clamp(p,int2(0,0),int2(contentSize())-1);p+=int2(contentOrigin());return sourceImage.Load(int3(p,0));}
float4 sharp(float2 uv,uint factor){
 float2 inverseFactor=1.0/float2(uint2(factor,factor));float2 p=uv*float2(contentSize()*factor)-0.5;
 int2 lo=int2(floor(p));float2 weight=frac(p);
 float4 a=fetch(int2(floor(float2(lo)*inverseFactor))),b=fetch(int2(floor(float2(lo+int2(1,0))*inverseFactor)));
 float4 c=fetch(int2(floor(float2(lo+int2(0,1))*inverseFactor))),d=fetch(int2(floor(float2(lo+int2(1,1))*inverseFactor)));
 return lerp(lerp(a,b,weight.x),lerp(c,d,weight.x),weight.y);
}
[numthreads(8,8,1)]
void main(uint3 id : SV_DispatchThreadID){
 uint2 p=id.xy;if(any(p>=outputSize))return;float2 uv=(float2(p)+0.5)/float2(outputSize);float4 colour;
 // Normal 2x replicates texels before sampling. Combine active
 // samplers with equal weights, then apply the CRT once.
 uint scale=(filterFlags&1u)!=0u?2u:1u;
 colour=float4(0,0,0,0);
 float count=0.0;
 if((filterFlags&4u)!=0u){colour+=sharp(uv,max(1u,integerFactor)*scale);count+=1.0;}
 if((filterFlags&8u)!=0u){
    if(scale==2u)colour+=sharp(uv,2u);
    else {
        float2 q=clamp(uv*float2(contentSize()),float2(0.5,0.5),float2(contentSize())-0.5);
        q+=float2(contentOrigin());colour+=sourceImage.SampleLevel(linearSampler,q/float2(sourceSize),0);
    }
    count+=1.0;
 }
 if((filterFlags&16u)!=0u||count==0.0){
    uint2 pixel=uint2(uv*float2(contentSize()*scale));
    colour+=fetch(int2(pixel/scale));count+=1.0;
 }
 colour/=count;
 if((filterFlags&2u)!=0u){
  float phase=(float(p.y)+0.5)*float(contentSize().y)/float(outputSize.y);
  float scan=0.87-0.13*cos(6.28318530718*phase);float2 position=uv*2.0-1.0;
  float vignette=1.0-0.12*dot(position,position);float3 triad=float3(p.x%3u==0u?1.0:0.94,p.x%3u==1u?1.0:0.94,p.x%3u==2u?1.0:0.94);
  colour.rgb*=scan*vignette*triad;
 }
 outputImage[p]=float4(saturate(colour.rgb),1.0);
}
)ALPHA_SHADER";
inline constexpr char restore_canvas[]=R"ALPHA_SHADER(StructuredBuffer<uint> sourceFramebuffer : register(t0);
StructuredBuffer<uint> sourceMesh : register(t1);
RWStructuredBuffer<uint> targetFramebuffer : register(u0);
RWStructuredBuffer<uint> targetMesh : register(u1);
cbuffer Geometry : register(b0){int originX;int originY;uint sourceWidth;uint sourceHeight;};
[numthreads(8,8,1)]
void main(uint3 id : SV_DispatchThreadID){
 uint2 p=id.xy;if(p.x>=512u||p.y>=256u)return;
 int2 q=int2(p)-int2(originX,originY);bool valid=all(q>=0)&&q.x<int(sourceWidth)&&q.y<int(sourceHeight);
 for(uint bank=0;bank<2;++bank){uint dest=bank*131072u+p.y*512u+p.x,src=bank*131072u+uint(q.y)*512u+uint(q.x);targetFramebuffer[dest]=valid?sourceFramebuffer[src]:0u;targetMesh[dest]=valid?sourceMesh[src]:0u;}
}
)ALPHA_SHADER";
}
