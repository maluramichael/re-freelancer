// Shaders of the OpenGL renderer (render/gl_renderer.cpp), GLSL 3.30, compiled when the renderer starts. They repeat
// the arithmetic of the software renderer (render/soft_renderer.cpp) as render/metal_shader.h does. Blending is the
// card's: OpenGL 3.3 cannot read the target pixel, so a shader hands over whole numbers and the card rounds the
// mixture. The frame has row 0 on top, so y points down in every shader.
#pragma once

namespace fl {

// CardDraw of render/card_frame.h. In front of both shaders of a draw.
constexpr const char* kGlDrawBlock = R"glsl(
layout(std140) uniform Params {
    vec4 clip[4];   // rows of projection * view * world
    vec4 world[3];  // rows
    vec4 light_at[4];      // fl::SceneLight: towards the light; w: 1 for a point light, then its place
    vec4 light_color[4];   // 0..1; w: range
    vec4 light_fading[4];
    vec4 ambient;    // 0..1; w: number of lights
    vec4 tint;       // 0..255, the colour of the draw
    vec4 glow;       // 0..255, the material's own light; w: 1 with a texture that glows
    vec4 fog_color;  // 0..255
    vec4 size;       // of the target; z: share of the fog on the backdrop
    vec4 fog;        // from, to; z: opacity, 0..255
    uvec4 flags;     // textured, prelit or backdrop, fog, Blend
};
)glsl";

constexpr const char* kGlSceneVertex = R"glsl(
layout(location = 0) in vec3 position;
layout(location = 1) in vec3 direction;
layout(location = 2) in uint argb;
layout(location = 3) in vec2 texture_at;
out vec2 uv;
out vec4 color;  // of the vertex, or the light times the colour of the draw
invariant gl_Position;  // a part drawn twice lies at the same depth in both programs

// What reaches a corner, before the colour of the material.
vec3 light_on(vec3 point, vec3 normal) {
    vec3 sum = ambient.rgb;
    for (int i = 0; i < int(ambient.w); ++i) {
        vec3 towards = light_at[i].xyz;
        float strength = 1.0;
        if (light_at[i].w > 0.0) {
            vec3 way = towards - point;
            float apart = sqrt(dot(way, way));
            if (apart > light_color[i].w || apart <= 0.0) continue;
            towards = way * (1.0 / apart);
            vec3 fading = light_fading[i].xyz;
            strength = 1.0 / (fading.x + (fading.y + fading.z * apart) * apart);
        }
        sum += light_color[i].rgb * (max(0.0, dot(normal, towards)) * strength);
    }
    return sum;
}

void main() {
    vec4 at;
    for (int i = 0; i < 4; ++i)
        at[i] = clip[i].x * position.x + clip[i].y * position.y + clip[i].z * position.z + clip[i].w;
    vec2 place = vec2(at.x, -at.y);
    if (at.w > 0.0 && at.z >= 0.0) {
        // Corners snap to the grid. One behind the near plane is cut away, its place only gives the direction.
        vec2 pixel = (place * (1.0 / at.w) + 1.0) * 0.5 * size.xy;
        pixel = floor(pixel * 256.0 + 0.5) / 256.0;
        place = (pixel / size.xy * 2.0 - 1.0) * at.w;
    }
    gl_Position = vec4(place, 2.0 * at.z - at.w, at.w);
    uv = texture_at;
    color = vec4(argb >> 16 & 255u, argb >> 8 & 255u, argb & 255u, argb >> 24) / 255.0;
    if (flags.y == 0u) {
        vec3 normal, point;
        for (int i = 0; i < 3; ++i) {
            normal[i] = dot(world[i].xyz, direction);
            point[i] = dot(world[i].xyz, position) + world[i].w;
        }
        float len = sqrt(dot(normal, normal));
        if (len > 0.0) normal *= 1.0 / len;
        color.rgb = min(vec3(1.0), tint.rgb / 255.0 * light_on(point, normal) + glow.rgb / 255.0);
    }
}
)glsl";

// In front of every fragment shader. Textures hold 0xAARRGGBB as one whole number.
constexpr const char* kGlSample = R"glsl(
uvec4 texel(usampler2D image, int x, int y) {
    uint argb = texelFetch(image, ivec2(x, y), 0).r;
    return uvec4(argb >> 16 & 255u, argb >> 8 & 255u, argb & 255u, argb >> 24);
}

// 0..255
vec4 sample_at(usampler2D image, vec2 uv) {
    ivec2 size = textureSize(image, 0);
    vec2 at = (uv - floor(uv)) * vec2(size) - 0.5;
    vec2 corner = floor(at);
    uvec2 f = uvec2((at - corner) * 256.0 + 0.5);
    ivec2 first = ivec2(corner), second = first + 1;  // at most one texel outside
    first += ivec2(lessThan(first, ivec2(0))) * size;
    second -= ivec2(greaterThanEqual(second, size)) * size;
    uvec4 upper = texel(image, first.x, first.y) * (256u - f.x) + texel(image, second.x, first.y) * f.x;
    uvec4 lower = texel(image, first.x, second.y) * (256u - f.x) + texel(image, second.x, second.y) * f.x;
    return vec4(upper * (256u - f.y) + lower * f.y) * (1.0 / 65536.0);
}
)glsl";

// Behind kGlDrawBlock and kGlSample, in front of the shaders of a draw.
constexpr const char* kGlShade = R"glsl(
in vec2 uv;
in vec4 color;
uniform usampler2D picture;
layout(location = 0) out vec4 pixel;

// Texture times colour, what glows, then fog. `away`: the colour of the fog, `share`: how much of it.
vec3 shaded(vec3 colour, vec3 glowing, vec3 away, float share) {
    if (flags.y != 0u) colour = colour * tint.rgb / 255.0;  // the light of a corner holds it already
    vec3 lit = min(colour * clamp(color.rgb, 0.0, 1.0) + glowing, 255.0);
    return lit + (away - lit) * clamp(share, 0.0, 1.0);
}
)glsl";

// The alpha is the opacity, for a draw that is mixed over what is there.
constexpr const char* kGlSolidPixel = R"glsl(
uniform usampler2D glow_picture;
void main() {
    vec4 colour = flags.x != 0u ? sample_at(picture, uv) : vec4(255.0);
    // gl_FragCoord.w holds 1/w: the distance along the view
    float share = flags.z != 0u ? (1.0 / gl_FragCoord.w - fog.x) / (fog.y - fog.x) : 0.0;
    vec3 glowing = glow.w > 0.0 ? sample_at(glow_picture, uv).rgb : vec3(0.0);
    vec3 away = flags.w == 2u ? vec3(0.0) : fog_color.rgb;
    float alpha = flags.w == 0u ? fog.z : floor(colour.a * fog.z / 255.0 + 0.5);
    pixel = vec4(floor(shaded(colour.rgb, glowing, away, share) + 0.5), alpha) / 255.0;
}
)glsl";

constexpr const char* kGlBackdropPixel = R"glsl(
void main() {
    vec4 colour = flags.x != 0u ? sample_at(picture, uv) : vec4(255.0);
    vec3 away = flags.w == 2u ? vec3(0.0) : fog_color.rgb;  // what is added fades to nothing
    vec3 top = shaded(colour.rgb, vec3(0.0), away, size.z);
    pixel = floor(vec4(top, colour.a * clamp(color.a, 0.0, 1.0)) + 0.5) / 255.0;
}
)glsl";

// CardQuad of render/card_frame.h. In front of both shaders of a flat rectangle.
constexpr const char* kGlQuadBlock = R"glsl(
uniform vec4 quad[4];  // edges in pixels, the same for the pixels whose centre is inside, colour, size (z: textured)
)glsl";

constexpr const char* kGlQuadVertex = R"glsl(
void main() {
    vec4 whole = quad[1];
    vec2 at = vec2((gl_VertexID & 1) != 0 ? whole.z : whole.x, (gl_VertexID & 2) != 0 ? whole.w : whole.y);
    gl_Position = vec4(at / quad[3].xy * 2.0 - 1.0, 0.0, 1.0);
}
)glsl";

constexpr const char* kGlQuadPixel = R"glsl(
uniform usampler2D picture;
layout(location = 0) out vec4 pixel;
void main() {
    vec4 edges = quad[0], tint = quad[2], over = vec4(255.0);
    if (quad[3].z > 0.0) {
        vec2 half_texel = 0.5 / vec2(textureSize(picture, 0));
        vec2 at = (gl_FragCoord.xy - edges.xy) / (edges.zw - edges.xy);
        over = floor(sample_at(picture, min(max(at, half_texel), 1.0 - half_texel)) + 0.5);
    }
    pixel = over * tint / (255.0 * 255.0);
}
)glsl";

}  // namespace fl
