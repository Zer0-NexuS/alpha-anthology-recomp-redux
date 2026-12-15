StructuredBuffer<uint> v1ram : register(t0);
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
