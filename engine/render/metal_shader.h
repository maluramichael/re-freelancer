// Shader of the Metal renderer (render/metal_renderer.mm), compiled when the renderer starts. It repeats the arithmetic
// of the software renderer (render/soft_renderer.cpp) step by step: corners on a grid of 1/256 pixel, bilinear weights
// in steps of 1/256, one rounding to 8 bit at the end. Blending reads the target pixel in the shader, which every Apple
// GPU can do; fixed-function blending rounds differently.
#pragma once

namespace fl {

constexpr const char* kMetalShader = R"metal(
#include <metal_stdlib>
using namespace metal;
#pragma METAL fp contract(off)

struct VertexIn {  // fl::Vertex
    packed_float3 position;
    packed_float3 normal;
    uint color;
    packed_float2 uv;
};
struct DrawParams {
    float4 clip[4];   // rows of projection * view * world
    float4 world[3];  // rows
    float4 light_at[4];      // fl::SceneLight: towards the light; w: 1 for a point light, then its place
    float4 light_color[4];   // 0..1; w: range
    float4 light_fading[4];
    float4 ambient;   // 0..1; w: number of lights
    float4 color;     // 0..255
    float4 glow;      // 0..255, the material's own light; w: 1 with a texture that glows
    float4 fog_color; // 0..255
    float4 size;      // of the target; z: share of the fog on the backdrop
    float4 fog;       // from, to; z: opacity, 0..255
    uint4 flags;      // textured, prelit or backdrop, fog, Blend
};
struct Varying {
    float4 position [[position]];
    float2 uv;
    float4 color;  // of the vertex, or the light times the colour of the draw
};

static float4 unpacked(uint argb) {
    return float4((argb >> 16) & 255, (argb >> 8) & 255, argb & 255, argb >> 24);
}

// What reaches a corner, before the colour of the material.
static float3 light_on(constant DrawParams& p, float3 point, float3 normal) {
    float3 sum = p.ambient.rgb;
    for (int i = 0; i < int(p.ambient.w); ++i) {
        float3 towards = p.light_at[i].xyz;
        float strength = 1;
        if (p.light_at[i].w > 0) {
            const float3 way = towards - point;
            const float apart = sqrt(way.x * way.x + way.y * way.y + way.z * way.z);
            if (apart > p.light_color[i].w || apart <= 0) continue;
            towards = way * (1.0f / apart);
            const float4 fading = p.light_fading[i];
            strength = 1.0f / (fading.x + (fading.y + fading.z * apart) * apart);
        }
        const float facing = normal.x * towards.x + normal.y * towards.y + normal.z * towards.z;
        sum = sum + p.light_color[i].rgb * (max(0.0f, facing) * strength);
    }
    return sum;
}

vertex Varying scene_vertex(uint id [[vertex_id]], const device VertexIn* in [[buffer(0)]],
                            constant DrawParams& p [[buffer(1)]]) {
    const VertexIn v = in[id];
    const float3 at = v.position, n = v.normal;
    float4 clip;
    for (int i = 0; i < 4; ++i) clip[i] = p.clip[i].x * at.x + p.clip[i].y * at.y + p.clip[i].z * at.z + p.clip[i].w;
    if (clip.w > 0 && clip.z >= 0) {
        // Corners snap to the grid. One behind the near plane is cut away, its place only gives the direction.
        const float inverse_w = 1.0f / clip.w;
        float2 pixel = float2(clip.x * inverse_w + 1, 1 - clip.y * inverse_w) * 0.5f * p.size.xy;
        pixel = floor(pixel * 256 + 0.5f) / 256;
        clip.x = (pixel.x / p.size.x * 2 - 1) * clip.w;
        clip.y = (1 - pixel.y / p.size.y * 2) * clip.w;
    }
    Varying out;
    out.position = clip;
    out.uv = v.uv;
    out.color = unpacked(v.color) / 255.0f;
    if (!p.flags.y) {
        float3 normal;
        for (int i = 0; i < 3; ++i) normal[i] = p.world[i].x * n.x + p.world[i].y * n.y + p.world[i].z * n.z;
        const float len = sqrt(normal.x * normal.x + normal.y * normal.y + normal.z * normal.z);
        if (len > 0) normal *= 1.0f / len;
        float3 point;
        for (int i = 0; i < 3; ++i)
            point[i] = p.world[i].x * at.x + p.world[i].y * at.y + p.world[i].z * at.z + p.world[i].w;
        const float3 lit = light_on(p, point, normal);
        out.color.rgb = min(1.0f, p.color.rgb / 255.0f * lit + p.glow.rgb / 255.0f);
    }
    return out;
}

static int wrapped(int value, int size) {
    const int rest = value % size;
    return rest < 0 ? rest + size : rest;
}

static float4 texel(texture2d<float> t, int x, int y) {
    return floor(t.read(uint2(x, y)) * 255.0f + 0.5f);
}

// 0..255
static float4 sample_at(texture2d<float> t, float2 uv) {
    const int2 size(t.get_width(), t.get_height());
    const float2 at = (uv - floor(uv)) * float2(size) - 0.5f;
    const float2 corner = floor(at);
    const float2 f = floor((at - corner) * 256 + 0.5f) / 256;
    const int x0 = wrapped(int(corner.x), size.x), x1 = wrapped(int(corner.x) + 1, size.x);
    const int y0 = wrapped(int(corner.y), size.y), y1 = wrapped(int(corner.y) + 1, size.y);
    const float4 upper = texel(t, x0, y0) * (1 - f.x) + texel(t, x1, y0) * f.x;
    const float4 lower = texel(t, x0, y1) * (1 - f.x) + texel(t, x1, y1) * f.x;
    return upper * (1 - f.y) + lower * f.y;
}

// Texture times colour, what glows, then fog. `away`: the colour of the fog, `share`: how much of it.
static float3 shaded(Varying in, float3 colour, float3 glow, float3 away, float share, constant DrawParams& p) {
    if (p.flags.y) colour = colour * p.color.rgb / 255.0f;  // the light of a corner holds it already
    const float3 lit = min(colour * clamp(in.color.rgb, 0.0f, 1.0f) + glow, 255.0f);
    return lit + (away - lit) * clamp(share, 0.0f, 1.0f);
}

// 0..255, whole numbers. A function of its own: one fragment function must not call another.
static float4 solid_color(Varying in, constant DrawParams& p, texture2d<float> tex, texture2d<float> glowing) {
    const float4 colour = p.flags.x ? sample_at(tex, in.uv) : float4(255);
    // position.w holds 1/w: the distance along the view
    const float share = p.flags.z ? (1.0f / in.position.w - p.fog.x) / (p.fog.y - p.fog.x) : 0.0f;
    const float3 glow = p.glow.w > 0 ? sample_at(glowing, in.uv).rgb : float3(0);
    const float3 away = p.flags.w == 2 ? float3(0) : p.fog_color.rgb;
    const float alpha = p.flags.w ? colour.a * p.fog.z / 255.0f : p.fog.z;
    return floor(float4(shaded(in, colour.rgb, glow, away, share, p), alpha) + 0.5f);
}

fragment float4 solid_fragment(Varying in [[stage_in]], constant DrawParams& p [[buffer(1)]],
                               texture2d<float> tex [[texture(0)]], texture2d<float> glowing [[texture(1)]]) {
    return float4(solid_color(in, p, tex, glowing).rgb / 255.0f, 1.0f);
}

static uint3 modulate_twice(uint3 top, uint3 below) {
    return min((2 * top * below + 127) / 255, 255u);
}

// A solid draw that is mixed over what is there.
fragment float4 faded_fragment(Varying in [[stage_in]], float4 target [[color(0)]],
                               constant DrawParams& p [[buffer(1)]], texture2d<float> tex [[texture(0)]],
                               texture2d<float> glowing [[texture(1)]]) {
    const uint4 top = uint4(solid_color(in, p, tex, glowing));
    const uint3 below = uint3(target.rgb * 255.0f + 0.5f);
    uint3 mixed = (top.rgb * top.a + below * (255 - top.a) + 127) / 255;
    if (p.flags.w == 2) mixed = min(below + (top.rgb * top.a + 127) / 255, 255u);
    if (p.flags.w == 3) mixed = modulate_twice(top.rgb, below);
    return float4(float3(mixed) / 255.0f, 1.0f);
}

fragment float4 backdrop_fragment(Varying in [[stage_in]], float4 target [[color(0)]],
                                  constant DrawParams& p [[buffer(1)]], texture2d<float> tex [[texture(0)]]) {
    const float4 colour = p.flags.x ? sample_at(tex, in.uv) : float4(255);
    const bool adds = p.flags.w == 2;
    const float3 away = adds ? float3(0) : p.fog_color.rgb;
    const uint3 top = uint3(shaded(in, colour.rgb, float3(0), away, p.size.z, p) + 0.5f);
    const uint alpha = uint(colour.a * clamp(in.color.a, 0.0f, 1.0f) + 0.5f);
    const uint3 below = uint3(target.rgb * 255.0f + 0.5f);
    uint3 out = top;
    if (p.flags.w == 1) out = (top * alpha + below * (255 - alpha) + 127) / 255;
    if (adds) out = min(below + top, 255u);
    if (p.flags.w == 3) out = modulate_twice(top, below);
    return float4(float3(out) / 255.0f, 1.0f);
}

struct QuadParams {
    float4 edges;  // left, top, right, bottom in pixels
    float4 whole;  // the same for the pixels whose centre is inside
    float4 color;  // 0..255
    float4 size;   // of the target; z: textured
};

vertex float4 quad_vertex(uint id [[vertex_id]], constant QuadParams& p [[buffer(1)]]) {
    const float2 at(id & 1 ? p.whole.z : p.whole.x, id & 2 ? p.whole.w : p.whole.y);
    return float4(at.x / p.size.x * 2 - 1, 1 - at.y / p.size.y * 2, 0, 1);
}

fragment float4 quad_fragment(float4 at [[position]], float4 target [[color(0)]], constant QuadParams& p [[buffer(1)]],
                              texture2d<float> tex [[texture(0)]]) {
    float4 over(255);
    if (p.size.z > 0) {
        const float2 half_texel = 0.5f / float2(tex.get_width(), tex.get_height());
        const float2 uv = (at.xy - p.edges.xy) / (p.edges.zw - p.edges.xy);
        over = floor(sample_at(tex, min(max(uv, half_texel), 1.0f - half_texel)) + 0.5f);
    }
    const float alpha = over.a * p.color.a / (255.0f * 255.0f);
    const float3 under = floor(target.rgb * 255.0f + 0.5f);
    const float3 value = over.rgb * p.color.rgb / 255.0f * alpha + under * (1 - alpha);
    return float4(floor(value + 0.5f) / 255.0f, 1.0f);
}
)metal";

}  // namespace fl
