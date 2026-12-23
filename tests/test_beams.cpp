// Beam weapons: the streaks of beam_effects.ini, drawn from their own numbers and put on the shots that name them.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

#include "core/bmp.h"
#include "core/text.h"
#include "data/arsenal.h"
#include "data/install.h"
#include "game/battle.h"
#include "game/battle_view.h"
#include "game/beam.h"
#include "re/test.h"
#include "render/soft_renderer.h"

namespace {

using re::test::check;

fl::BeamStyle made_up_bolt() {
    fl::BeamStyle style;
    style.bolt = true;
    style.tip_length = 5;
    style.core_length = 60;
    style.tail_length = 15;
    style.head_width = 3;
    style.core_width = 1.5f;
    style.sec_core_width = 1;
    style.tip = style.outer = 0xFFFFFF00u;
    style.core = 0xFFFFFFFFu;
    style.sec_core = 0xFFFF9B00u;
    style.tail = 0xFFFF0000u;
    return style;
}

fl::Scene seen_from(fl::Vec3 eye, fl::Vec3 target) {
    fl::Scene scene;
    scene.view = fl::look_at(eye, target, {0, 1, 0});
    scene.projection = fl::perspective(0.9f, 16.0f / 9, 0.1f, 20000);
    return scene;
}

}  // namespace

RE_TEST(beam_ribbons_run_back_from_the_head_and_face_the_eye) {
    const fl::BeamStyle bolt = made_up_bolt();
    const std::vector<fl::Vertex> quads = fl::beam_vertices(bolt, {0, 0, 0}, {0, 0, -1}, {20, 0, 0});
    check(quads.size() % 4 == 0 && quads.size() / 4 <= fl::kBeamQuads, "quads of four, not more than the index list");
    check(quads.size() / 4 == 13, "three ribbons of four parts and the head: " + std::to_string(quads.size() / 4));
    float distant = 0, wide = 0, across = 0;
    for (const fl::Vertex& v : quads) {
        distant = std::max(distant, v.position.z);
        wide = std::max(wide, std::fabs(v.position.y));
        across = std::max(across, std::fabs(v.position.x));
    }
    // The shot flies along -Z, so the beam trails towards +Z, as long as tip, core and tail together.
    check(std::fabs(distant - fl::beam_length(bolt)) < 1e-3f && fl::beam_length(bolt) == 80, "as long as its parts");
    // Seen from +X the ribbon spreads along Y, the head a bit more than half its width to each side, and not at all
    // towards the eye.
    check(across < 1e-4f && std::fabs(wide - 2.25f) < 1e-4f, "wide across the line of sight: " + std::to_string(wide));
    // The end of the tail is black: added to a picture it is not there.
    const fl::Vertex& last = quads[15];  // the far end of the first ribbon of four quads
    check((last.color & 0xFFFFFFu) == 0 && (quads[0].color & 0xFFFFFFu) != 0, "bright at the head, black at the end");
    fl::BeamStyle spear = bolt;
    spear.bolt = false;
    check(fl::beam_vertices(spear, {}, {0, 0, -1}, {20, 0, 0}).size() / 4 == 7,
          "a spear: two ribbons of three, a head");
    spear.head_brightness = 0;
    check(fl::beam_vertices(spear, {}, {0, 0, -1}, {20, 0, 0}).size() / 4 == 6, "no brightness, no head");
    check(!fl::beam_vertices(spear, {}, {0, 0, -1}, {0, 0, 5}).empty(), "looking along it does not break it");
}

RE_TEST(beam_is_seen_in_a_picture) {
    const fl::BeamStyle bolt = made_up_bolt();
    fl::Scene scene = seen_from({30, 6, 90}, {0, 0, 30});
    std::vector<fl::Vertex> quads = fl::beam_vertices(bolt, {0, 0, 0}, {0, 0, -1}, {30, 6, 90});
    fl::Draw draw;
    draw.vertices = quads.data();
    draw.vertex_count = quads.size();
    draw.indices = fl::beam_indices();
    draw.index_count = quads.size() / 4 * 6;
    draw.two_sided = draw.backdrop = true;
    draw.blend = fl::Blend::Add;
    scene.draws.push_back(draw);
    const fl::Image picture = fl::render_software(scene, 640, 360);
    const auto lit = std::count_if(picture.pixels.begin(), picture.pixels.end(),
                                   [](std::uint32_t p) { return (p & 0xE0E0E0u) != 0 && p != 0xFF000000u; });
    check(lit > 60, "lit pixels: " + std::to_string(lit));
    if (const char* folder = std::getenv("FREELANCER_PICTURES"))
        fl::write_bmp(std::string(folder) + "/beam-made-up.bmp", picture);
}

// The beams of the installation and the guns that fire them.
RE_TEST_DATA(data_beams_of_beam_effects_ini) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::EffectCatalogue catalogue = fl::load_effect_catalogue(install);
    long long bolts = 0, spears = 0, sound = 0;
    for (const auto& entry : catalogue.beams) {
        const fl::BeamStyle& beam = entry.second;
        (beam.bolt ? bolts : spears)++;
        sound += beam.tip_length > 0 && beam.tail_length > 0 && beam.head_width > 0 && beam.core_width > 0 &&
                 beam.head_brightness >= 0 && beam.trail_brightness > 0 && (beam.bolt ? beam.core_length > 0 : true);
    }
    check(bolts == 4 && spears == 51,
          "4 bolts and 51 spears: " + std::to_string(bolts) + ", " + std::to_string(spears));
    check(sound == static_cast<long long>(catalogue.beams.size()), "every beam has lengths, widths and a trail");
    re::test::progress("beams", sound, static_cast<long long>(catalogue.beams.size()));

    // Every [Effect] that names a beam finds it, and every gun with only a beam shows it.
    long long named = 0, known = 0, only = 0, only_known = 0;
    for (const auto& entry : catalogue.effects) {
        if (entry.second.beam.empty()) continue;
        ++named;
        known += catalogue.beam(entry.first) != nullptr;
    }
    for (const auto& entry : fl::load_guns(install)) {
        const auto effect = catalogue.effects.find(fl::lower(entry.second.projectile_effect));
        if (effect == catalogue.effects.end() || !effect->second.visual.empty() || effect->second.beam.empty())
            continue;
        ++only;
        only_known += catalogue.beam(entry.second.projectile_effect) != nullptr;
    }
    check(only == 92, "92 guns with a beam as their only projectile: " + std::to_string(only));
    check(only_known == only, "all of them find their beam: " + std::to_string(only_known));
    check(known * 100 >= named * 95,
          "beams found by their effects: " + std::to_string(known) + " of " + std::to_string(named));
    re::test::progress("gun_beams", only_known, only);
}

// A real laser shot flies, and its draw is an added beam that moves with the shot.
RE_TEST_DATA(data_a_laser_shot_is_drawn_as_its_beam) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::EffectCatalogue catalogue = fl::load_effect_catalogue(install);
    const auto guns = fl::load_guns(install);
    const fl::GunArch* chosen = nullptr;
    for (const auto& entry : guns) {
        const auto effect = catalogue.effects.find(fl::lower(entry.second.projectile_effect));
        if (effect == catalogue.effects.end() || !effect->second.visual.empty() || effect->second.beam.empty())
            continue;
        if (entry.second.range() > 300 && entry.second.hull_damage > 0) chosen = &entry.second;
        if (chosen) break;
    }
    check(chosen != nullptr, "a gun with only a beam");
    if (!chosen) return;
    fl::ShipSpec spec;
    spec.hull = 100;
    spec.power = {100, 10};
    fl::GunMount mount;
    mount.weapon = "beam_gun";
    mount.gun = *chosen;
    spec.guns.push_back(mount);
    fl::Battle battle;
    const int id = battle.add(spec, 0, {});
    battle.fly_outside(id);
    battle.set_trigger(id, {true, {0, 0, -300}});
    for (int i = 0; i < 6; ++i) battle.step();
    fl::BattleView view(install);
    view.update(battle, battle.take_events());
    fl::Scene scene = seen_from({40, 5, 60}, {0, 0, -80});
    view.draw(scene, battle, id);
    long long added = 0;
    for (const fl::Draw& draw : scene.draws)
        added += draw.blend == fl::Blend::Add && draw.backdrop && draw.index_count > 0;
    check(!battle.shots().empty() && added >= 1, "the shot is drawn as an added beam: " + std::to_string(added));
}
