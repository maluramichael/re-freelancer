// Renderer and format pieces on made-up data: these run without the game.
#include <cstdint>

#include "assets/mesh.h"
#include "assets/texture.h"
#include "core/files.h"
#include "re/test.h"
#include "render/soft_renderer.h"
#include "transparency_case.h"

namespace {

using re::test::check;

// A triangle facing the camera, which sits at the origin and looks along -Z.
struct Triangle {
    fl::Vertex vertices[3];
    std::uint16_t indices[3] = {0, 1, 2};

    explicit Triangle(float z) {
        const fl::Vec3 corners[3] = {{-1, -1, z}, {1, -1, z}, {0, 1, z}};
        for (int i = 0; i < 3; ++i) {
            vertices[i].position = corners[i];
            vertices[i].normal = {0, 0, 1};
        }
    }

    fl::Draw draw(std::uint32_t color) const {
        fl::Draw d;
        d.vertices = vertices;
        d.vertex_count = 3;
        d.indices = indices;
        d.index_count = 3;
        d.color = color;
        return d;
    }
};

std::uint32_t middle(const fl::Image& image) {
    return image.pixels[static_cast<size_t>(image.height / 2) * image.width + image.width / 2];
}

}  // namespace

RE_TEST(software_draws_transparent_materials) {
    fl::test::check_transparency();
}

RE_TEST(render_light_depth_and_culling) {
    const Triangle near_one(-3), far_one(-6);
    fl::Scene scene;
    scene.projection = fl::perspective(1.0f, 1.0f, 0.1f, 100.0f);
    scene.lightings = {fl::grey_lighting({0, 0, 1})};
    scene.draws = {near_one.draw(0xFF00FF00u), far_one.draw(0xFFFF0000u)};
    fl::Image image = fl::render_software(scene, 64, 64);
    check(middle(image) == 0xFF00FF00u, "the nearer triangle hides the farther one, fully lit");
    check(image.pixels[0] == scene.background, "the corner stays empty");

    scene.lightings = {fl::grey_lighting({0, 0, -1})};
    check(middle(fl::render_software(scene, 64, 64)) == 0xFF004000u, "without light only the ambient share");

    fl::Draw back = near_one.draw(0xFFFFFFFFu);
    back.world = fl::translation({0, 0, -3}) * fl::rotation_y(3.14159265f) * fl::translation({0, 0, 3});
    scene.draws = {back};
    check(middle(fl::render_software(scene, 64, 64)) == scene.background, "the back is not drawn");
    scene.draws[0].two_sided = true;
    check(middle(fl::render_software(scene, 64, 64)) != scene.background, "two-sided materials show their back");
}

// A light has a colour, several add up, and only the sum with the ambient light ends at white.
RE_TEST(render_coloured_lights) {
    const Triangle triangle(-3);
    fl::Scene scene;
    scene.projection = fl::perspective(1.0f, 1.0f, 0.1f, 100.0f);
    scene.draws = {triangle.draw(0xFF808080u)};
    fl::SceneLighting& lighting = scene.lightings[0];
    lighting.ambient = {30 / 255.0f, 50 / 255.0f, 80 / 255.0f};
    lighting.count = 0;
    scene.draws[0].color = 0xFFFFFFFFu;
    check(middle(fl::render_software(scene, 64, 64)) == 0xFF1E3250u, "the ambient light of New York alone");
    lighting.count = 2;
    lighting.lights[0].at = lighting.lights[1].at = {0, 0, 1};
    lighting.lights[0].color = {0.2f, 0, 0};
    lighting.lights[1].color = {0, 0, 0.4f};
    check(middle(fl::render_software(scene, 64, 64)) == 0xFF5132B6u, "a red and a blue light on top");
    lighting.lights[0].color = {1.5f, 1.5f, 1.5f};
    lighting.ambient = {};
    lighting.count = 1;
    scene.draws[0].color = 0xFF808080u;
    check(middle(fl::render_software(scene, 64, 64)) == 0xFFC0C0C0u, "more than white on a grey material");
}

// A 4x4 DXT1 block with one colour, and a 2x1 TGA stored bottom-up with a palette.
// "Ec" counts before the texture and "Et" after it, both without light.
RE_TEST(render_materials_that_glow) {
    const Triangle triangle(-3);
    const fl::Image grey{1, 1, {0xFF808080u}}, lamps{1, 1, {0xFF102030u}};
    fl::Scene scene;
    scene.projection = fl::perspective(1.0f, 1.0f, 0.1f, 100.0f);
    scene.lightings = {fl::grey_lighting({0, 0, -1}, 0)};
    scene.draws = {triangle.draw(0xFFFFFFFFu)};
    fl::Draw& draw = scene.draws[0];
    draw.glow = 0x00406080u;
    check(middle(fl::render_software(scene, 64, 64)) == 0xFF406080u, "no light: its own colour");
    draw.texture = &grey;
    check(middle(fl::render_software(scene, 64, 64)) == 0xFF203040u, "times the texture");
    draw.glow_texture = &lamps;
    check(middle(fl::render_software(scene, 64, 64)) == 0xFF305070u, "and the texture that glows on top");
    scene.lightings = {fl::grey_lighting({0, 0, 1}, 0)};
    check(middle(fl::render_software(scene, 64, 64)) == 0xFF90A0B0u, "light and glow end at white before the texture");
    draw.backdrop = true;
    check(middle(fl::render_software(scene, 64, 64)) == 0xFF808080u, "the sky takes neither");
}

RE_TEST(texture_decodes_dds_and_tga) {
    fl::Bytes dds(128 + 8, 0);
    const char magic[] = "DDS ";
    for (int i = 0; i < 4; ++i) dds[i] = static_cast<std::uint8_t>(magic[i]);
    dds[12] = dds[16] = 4;
    for (int i = 0; i < 4; ++i) dds[84 + i] = static_cast<std::uint8_t>("DXT1"[i]);
    dds[128] = 0x00;
    dds[129] = 0xF8;  // pure red in 5:6:5
    const fl::Image a = fl::decode_texture({dds.data(), dds.size()});
    check(a.width == 4 && a.pixels[5] == 0xFFFF0000u, "DXT1 block");

    const fl::Bytes tga = {0, 1, 1, 0, 0, 2, 0, 24, 0, 0, 0, 0, 2, 0, 1, 0, 8, 0, 0, 0, 255, 0, 255, 0, 1, 0};
    const fl::Image b = fl::decode_texture({tga.data(), tga.size()});
    check(b.width == 2 && b.pixels[0] == 0xFF00FF00u && b.pixels[1] == 0xFFFF0000u, "palette TGA");
    // The same with two rows, the lower one green as its header has it: in a model the stored order counts.
    const fl::Bytes rows = {0, 1, 1, 0, 0, 2, 0, 24, 0, 0, 0, 0, 1, 0, 2, 0, 8, 0, 0, 0, 255, 0, 255, 0, 1, 0};
    check(fl::decode_texture({rows.data(), rows.size()}).pixels[0] == 0xFFFF0000u, "top row last");
    check(fl::decode_texture({rows.data(), rows.size()}, fl::TgaRows::AsStored).pixels[0] == 0xFF00FF00u, "as stored");

    bool refused = false;
    try {
        fl::decode_texture({tga.data(), 20});
    } catch (const std::exception&) {
        refused = true;
    }
    check(refused, "a cut file is refused");
}

RE_TEST(mesh_name_crc) {
    check(fl::name_crc("abc") == fl::name_crc("ABC"), "case does not matter");
    check(fl::name_crc("") == 0, "the empty name");
}
