#pragma once

#include "compare_pictures.h"
#include "re/test.h"
#include "render/card_renderer.h"
#include "render/soft_renderer.h"

namespace fl::test {

inline void check_transparency(CardRenderer* renderer = nullptr, int levels = 0) {
    const Panel glass({16, 16, 240, 240}, 0.25f), distant({16, 16, 240, 240}, 0.5f);
    const Panel wall({16, 16, 240, 240}, 0.75f), pillar({16, 16, 64, 240}, 0.125f);
    const Image half{1, 1, {0x80FFFFFFu}};
    Scene scene;
    scene.draws = {glass.draw(0xFFFF0000u, &half), distant.draw(0xFF00FF00u), glass.draw(0xFF808080u, &half),
                   wall.draw(0xFF0000FFu), pillar.draw(0xFFFFFFFFu)};
    scene.draws[0].blend = scene.draws[1].blend = scene.draws[2].blend = Blend::Alpha;
    for (size_t i = 0; i < 3; ++i) scene.draws[i].material_opacity = 0.5f;
    Image picture;
    if (renderer)
        re::test::check(renderer->draw(scene, 256, 256, &picture), "transparent panels drawn and read back");
    else
        picture = render_software(scene, 256, 256);
    if (picture.pixels.size() != 256 * 256) return;
    const Image expected{2, 1, {0xFF506867u, 0xFFFFFFFFu}};
    const Image actual{2, 1, {picture.pixels[128 * 256 + 128], picture.pixels[128 * 256 + 32]}};
    re::test::check(share_off(actual, expected, levels) == 0,
                    "far green, near red, then near grey (same depth); pillar hides all three: " +
                        std::to_string(actual.pixels[0] & 0xFFFFFFu));
}

}  // namespace fl::test
