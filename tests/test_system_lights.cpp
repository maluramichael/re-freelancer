// The light of the star systems: which lights reach an object, how much of them, and that they arrive in the picture.
#include <cmath>
#include <string>
#include <vector>

#include "assets/ini.h"
#include "core/text.h"
#include "data/fields.h"
#include "data/install.h"
#include "data/system_lights.h"
#include "data/texts.h"
#include "data/universe.h"
#include "game/voyage.h"
#include "re/test.h"
#include "render/world_light.h"

namespace {

using re::test::check;

constexpr bool kEnglish = false;

bool near_to(fl::Vec3 a, fl::Vec3 b, float most = 1e-4f) {
    return fl::length(a - b) <= most;
}

std::string text(fl::Vec3 v) {
    return std::to_string(v.x) + ", " + std::to_string(v.y) + ", " + std::to_string(v.z);
}

fl::SystemLight lamp(fl::Vec3 position, float range) {
    fl::SystemLight light;
    light.position = position;
    light.color = {1, 1, 1};
    light.range = range;
    light.point = true;
    return light;
}

fl::SystemLight sun(fl::Vec3 position, float range) {
    fl::SystemLight light = lamp(position, range);
    light.point = false;
    light.curve = {{0.0f, 1.0f}, {1.0f, 0.5f}, {2.0f, 0.0f}};
    return light;
}

}  // namespace

RE_TEST(lights_fade_along_their_curve) {
    const fl::SystemLight light = sun({}, 1000);
    check(light.strength(0) == 1 && light.strength(500) == 0.5f, "the points of the curve lie evenly over the range");
    check(std::fabs(light.strength(750) - 0.25f) < 1e-5f, "a straight line between two points");
    check(light.strength(1000) == 0 && light.strength(5000) == 0, "nothing from the range on");
    check(lamp({}, 10).strength(5000) == 1, "without a curve the card does the fading");
}

RE_TEST(lights_reach_an_object_as_in_the_original) {
    fl::SystemLights system;
    system.ambient = {0.1f, 0.2f, 0.3f};
    system.lights = {sun({1000, 0, 0}, 2000)};
    const fl::SceneLighting lit = fl::lighting_at(system, {}, {{0, 0, 0}, 10});
    check(near_to(lit.ambient, system.ambient) && lit.count == 1, "the ambient light and the sun");
    check(near_to(lit.lights[0].at, {1, 0, 0}) && !lit.lights[0].point, "the sun is a direction");
    check(near_to(lit.lights[0].color, {0.5f, 0.5f, 0.5f}), "half its range away: " + text(lit.lights[0].color));
    check(fl::lighting_at(system, {}, {{5000, 0, 0}, 10}).count == 0, "out of its range there is no sun");

    // A light far above is one of the four that are looked at and shines on nothing.
    system.lights = {lamp({0, 9000, 0}, 500), lamp({}, 400), lamp({}, 300), lamp({}, 200), lamp({}, 100)};
    const fl::SceneLighting four = fl::lighting_at(system, {}, {{0, 0, 0}, 10});
    check(
        four.count == 3 && four.lights[0].range == 400 && four.lights[2].range == 200,
        "four with the longest range, seen from above, and of them those that are near: " + std::to_string(four.count));

    fl::SystemLight fixed = sun({90000, 0, 0}, 100);
    fixed.curve.clear();
    fixed.direction = {0, 0, -1};
    fixed.position = {0, 5000, 0};
    system.lights = {fixed};
    const fl::SceneLighting flat = fl::lighting_at(system, {}, {{0, 0, 0}, 10});
    check(flat.count == 1 && near_to(flat.lights[0].at, {0, 0, 1}) && near_to(flat.lights[0].color, {1, 1, 1}),
          "without a curve a light shines its own way at full strength");
}

RE_TEST(lights_of_a_nebula_take_over_with_the_depth) {
    fl::SystemLights system;
    system.ambient = {0.2f, 0.2f, 0.2f};
    fl::Nebula nebula;
    nebula.region.zone.size = {1000, 1000, 1000};
    nebula.fog_far = 400;
    nebula.ambient = fl::Vec3{0.6f, 0.4f, 0.2f};
    const auto ambient = [&](float x) { return fl::lighting_at(system, {nebula}, {{x, 0, 0}, 1}).ambient; };
    check(near_to(ambient(1200), system.ambient), "outside the light of the system");
    check(near_to(ambient(800), {0.4f, 0.3f, 0.2f}), "half the way of the fog inside: " + text(ambient(800)));
    check(near_to(ambient(500), *nebula.ambient) && near_to(ambient(0), *nebula.ambient), "deep inside its own");
    nebula.ambient.reset();
    check(near_to(ambient(0), system.ambient), "a nebula without a light of its own changes nothing");
}

// Every system loads, and what New York's file says stands in the scene of a flight before Fort Bush.
RE_TEST_DATA(data_lights_of_the_systems_arrive_in_the_flight) {
    const fl::Install install = fl::open_install(game_dir);
    size_t lights = 0;
    for (const fl::StarSystem& listed : fl::list_systems(install))
        lights += fl::load_system_lights(install, listed.nickname).lights.size();
    check(lights > 100, "lights of all systems: " + std::to_string(lights));

    fl::Vec3 ambient, sun_color, sun_place;
    float range = 0;
    const auto triple = [](const fl::IniSection& section, const char* key) {
        const std::vector<float> v = fl::numbers(section, key);
        return fl::Vec3{v.at(0), v.at(1), v.at(2)};
    };
    for (const fl::IniSection& section : fl::read_system(install, "Li01")) {
        if (fl::same_name(section.name, "Ambient")) ambient = triple(section, "color");
        if (!fl::same_name(section.name, "LightSource") || fl::numbers(section, "range").at(0) < range) continue;
        range = fl::numbers(section, "range").at(0);
        sun_color = triple(section, "color");
        sun_place = triple(section, "pos");
    }
    check(near_to(ambient, {30, 50, 80}) && near_to(sun_color, {255, 255, 255}), "the file: " + text(ambient));

    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kEnglish);
    voyage.space().enter("Li01");
    const auto lit_at = [&voyage](fl::Vec3 at) {
        voyage.space().ship().position = at;
        const fl::Scene scene = voyage.show(16.0f / 9);
        return scene.lightings.at(scene.draws.back().light);
    };
    const fl::Vec3 at{8000, 100, -50500};  // Fort Bush is at 6173, 0, -50515
    const fl::SceneLighting ship = lit_at(at);
    check(near_to(ship.ambient, ambient * (1.0f / 255)), "ambient light at the ship: " + text(ship.ambient * 255.0f));
    const fl::Vec3 way = sun_place - at;
    const float share = fl::length(way) / range;
    check(ship.count == 1 && near_to(ship.lights[0].at, fl::normalize(way)), "the sun stands where the file has it");
    // The curve DYNAMIC_DIRECTION is 1 - share * share, in five straight pieces.
    const fl::Vec3 expected = sun_color * ((1 - share * share) / 255);
    check(near_to(ship.lights[0].color, expected, 0.03f), "its colour: " + text(ship.lights[0].color));
    const fl::SceneLighting manhattan = lit_at({-36500, 300, -25000});
    check(manhattan.count == 2 && manhattan.lights[1].point &&
              near_to(manhattan.lights[1].color, fl::Vec3{184, 194, 218} * (1 / 255.0f)),
          "a lamp hangs at Manhattan: " + std::to_string(manhattan.count));

    const fl::Scene scene = voyage.show(16.0f / 9, fl::Culling::None);
    size_t lit_as_the_file = 0;
    for (const fl::Draw& draw : scene.draws) lit_as_the_file += !draw.prelit && !draw.backdrop && draw.light > 0;
    check(lit_as_the_file > 100, "draws in the light of the system: " + std::to_string(lit_as_the_file));
}
