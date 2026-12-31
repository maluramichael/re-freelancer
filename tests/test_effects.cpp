// Particle effects: the .ale reader and the simulation against a small effect built here, then every effect file, the
// INI files that name effects and the guns of a real installation.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>

#include "assets/effect.h"
#include "assets/mesh.h"
#include "assets/texture.h"
#include "core/bmp.h"
#include "core/files.h"
#include "core/text.h"
#include "data/arsenal.h"
#include "data/install.h"
#include "game/particles.h"
#include "re/test.h"
#include "render/soft_renderer.h"

namespace {

using re::test::check;

// --- A made-up effect file ---

struct Writer {
    fl::Bytes bytes;

    void word(std::uint32_t value, int width = 4) {
        for (int i = 0; i < width; ++i) bytes.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
    }
    void real(float value) {
        std::uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        word(bits);
    }
    void name(const std::string& text) {
        word(static_cast<std::uint32_t>(text.size() + 1), 2);
        bytes.insert(bytes.end(), text.begin(), text.end());
        bytes.resize(bytes.size() + 1 + ((text.size() + 1) & 1));
    }
    void property(std::uint32_t type, const char* id) {
        word(type, 2);
        word(fl::ale_id(id));
    }
    void constant_curve(const char* id, float value) {
        property(0x202, id);
        word(1, 1);  // easing
        word(1, 1);  // one curve
        real(0);     // sparam
        real(value);
        word(0, 4);  // no loop, no keys
    }
    void node(const char* kind, const char* node_name) {
        name(kind);
        property(0x103, "Node_Name");
        name(node_name);
    }
};

fl::Bytes node_library(std::uint32_t source, std::uint32_t target) {
    Writer out;
    out.real(1.1f);
    out.word(2);
    out.node("FxConeEmitter", "made_up_emitter");
    out.constant_curve("Emitter_Frequency", 10);
    out.constant_curve("Emitter_InitLifeSpan", 1);
    out.constant_curve("Emitter_Pressure", 2);
    out.property(0x105, "Node_Transform");
    out.word(0, 4);  // no transform
    out.word(0, 2);
    out.node("FxBasicAppearance", "made_up_appearance");
    out.property(0x200, "BasicApp_Size");
    out.word(1, 1);  // easing
    out.word(1, 1);  // one set
    out.real(0);     // sparam
    out.word(1, 1);  // easing
    out.word(1, 1);  // one key
    out.real(0);
    out.real(0.5f);
    out.property(0x104, "BasicApp_BlendInfo");
    out.word(source);
    out.word(target);
    out.word(0, 2);
    return out.bytes;
}

fl::Bytes effect_library() {
    Writer out;
    out.real(1.1f);
    out.word(1);
    out.name("made_up_effect");
    for (int i = 0; i < 4; ++i) out.real(0);
    out.word(3);
    const std::uint32_t parts[3][4] = {{1, fl::ale_id("a root"), 32768, 0},
                                       {0, fl::ale_id("made_up_emitter"), 0, 1},
                                       {0, fl::ale_id("made_up_appearance"), 32768, 2}};
    for (const auto& part : parts)
        for (const std::uint32_t value : part) out.word(value);
    out.word(1);
    out.word(1);
    out.word(2);
    return out.bytes;
}

// A UTF file with the two folders of an effect file and one leaf in each.
fl::Bytes effect_utf(std::uint32_t source = 5, std::uint32_t target = 2) {
    const std::string names("\\\0ALEffectLib\0AlchemyNodeLibrary\0", 33);
    const fl::Bytes effects = effect_library(), nodes = node_library(source, target);
    constexpr std::uint32_t kHeader = 56, kEntry = 44, kNodes = 5 * kEntry;
    const auto names_at = kHeader + kNodes, data_at = names_at + static_cast<std::uint32_t>(names.size());
    Writer out;
    out.bytes = {'U', 'T', 'F', ' '};
    for (const std::uint32_t value :
         {0x101u, kHeader, kNodes, 0u, kEntry, names_at, static_cast<std::uint32_t>(names.size()),
          static_cast<std::uint32_t>(names.size()), data_at})
        out.word(value);
    out.bytes.resize(kHeader);
    const auto entry = [&](std::uint32_t next, std::uint32_t name, std::uint32_t target, size_t size) {
        const size_t start = out.bytes.size();
        const std::uint32_t flags = size ? 0x80u : 0x10u;
        for (const std::uint32_t value : {next, name, flags, 0u, target}) out.word(value);
        out.word(static_cast<std::uint32_t>(size));
        out.word(static_cast<std::uint32_t>(size));
        out.bytes.resize(start + kEntry);
    };
    entry(0, 0, kEntry, 0);
    entry(3 * kEntry, 2, 2 * kEntry, 0);
    entry(0, 2, 0, effects.size());
    entry(0, 14, 4 * kEntry, 0);
    entry(0, 14, static_cast<std::uint32_t>(effects.size()), nodes.size());
    out.bytes.insert(out.bytes.end(), names.begin(), names.end());
    out.bytes.insert(out.bytes.end(), effects.begin(), effects.end());
    out.bytes.insert(out.bytes.end(), nodes.begin(), nodes.end());
    return out.bytes;
}

fl::Scene seen_from(fl::Vec3 eye, fl::Vec3 target) {
    fl::Scene scene;
    scene.view = fl::look_at(eye, target, {0, 1, 0});
    scene.projection = fl::perspective(0.9f, 16.0f / 9, 0.1f, 20000);
    return scene;
}

// --- Real data ---

struct Bounds {
    fl::Vec3 low{1e9f, 1e9f, 1e9f}, high{-1e9f, -1e9f, -1e9f};
    bool finite = true;

    void add(const fl::Scene& scene) {
        for (const fl::Draw& draw : scene.draws)
            for (size_t i = 0; i < draw.vertex_count; ++i) {
                const fl::Vec3 p = draw.vertices[i].position;
                finite = finite && std::isfinite(p.x + p.y + p.z);
                low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
                high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
            }
    }
};

// Plays an effect for a while at a fixed place; returns false if a vertex is not a number.
bool play(const fl::EffectFile& file, const fl::EffectDef& effect, long long& drawn) {
    fl::ParticleSystem system(file, effect, 1);
    fl::SpriteBook none;
    fl::Scene scene = seen_from({0, 10, 50}, {});
    Bounds bounds;
    bool any = false;
    for (int step = 0; step < 30; ++step) {
        system.update(1.0 / 30, fl::Mat4{}, 1);
        scene.draws.clear();
        system.draw(scene, none);
        any = any || !scene.draws.empty();
        bounds.add(scene);
    }
    drawn += any;
    return bounds.finite;
}

struct Tally {
    long long effects = 0, drawn = 0;
    long long parts = 0, known = 0;  // parts but the root, and those whose node is there
};

// Every effect of one file; false if one of them produces nonsense.
bool play_file(const std::string& path, Tally& tally) {
    const fl::EffectFile file = fl::parse_effects(fl::Utf::parse(fl::read_file(path)));
    bool finite = true;
    for (const fl::EffectDef& effect : file.effects) {
        ++tally.effects;
        for (const fl::EffectPart& part : effect.parts) {
            if (part.flag == 1) continue;
            ++tally.parts;
            tally.known += file.node(part.node) != nullptr;
        }
        finite = play(file, effect, tally.drawn) && finite;
    }
    return finite;
}

}  // namespace

RE_TEST(effect_names_are_case_exact_crcs) {
    static_assert(fl::ale_id("Node_Name") == 0xEFA8CE01u, "the id of a property");
    check(fl::ale_id("made_up") == fl::name_crc("Made_Up"), "a lower-case name has the CRC of the other files");
    check(fl::ale_id("Made_Up") != fl::ale_id("made_up"), "case counts");
}

RE_TEST(effect_values_follow_their_keys) {
    check(fl::eased(fl::Ease::Step, 0.9f, 1, 3) == 1, "step holds");
    check(fl::eased(fl::Ease::In, 0.5f, 0, 4) == 1, "slow start");
    check(fl::eased(fl::Ease::Out, 0.5f, 0, 4) == 3, "slow end");
    fl::Curve curve;
    curve.keys = {{0, 0, 0, 0}, {2, 2, 0, 0}};
    check(curve.value(1) == 1 && curve.value(5) == 2, "between and past the keys");
    curve.loop = 16;
    check(curve.value(5) == curve.value(1), "a repeating curve starts again");
    fl::FloatKeys keys;
    keys.sets = {{0, fl::Ease::Linear, {{0, 0}, {1, 10}}}, {1, fl::Ease::Linear, {{0, 0}, {1, 30}}}};
    check(keys.value(0, 0.5f) == 5 && keys.value(0.5f, 0.5f) == 10 && keys.value(2, 2) == 30, "keys and sparam");
}

RE_TEST(effect_file_is_read_and_played) {
    const fl::EffectFile file = fl::parse_effects(fl::Utf::parse(effect_utf()));
    check(file.nodes.size() == 2 && file.effects.size() == 1, "two nodes, one effect");
    const fl::EffectDef* effect = file.effect(fl::ale_id("made_up_effect"));
    check(effect && effect->parts.size() == 3 && effect->pairs.size() == 1, "three parts, one pair");
    if (!effect) return;
    fl::ParticleSystem system(file, *effect, 7);
    const fl::Mat4 at = fl::translation({10, 0, 0});
    for (int i = 0; i < 5; ++i) system.update(0.1, at, 1);
    check(system.count() == 5, "ten a second: " + std::to_string(system.count()));
    fl::SpriteBook none;
    fl::Scene scene = seen_from({10, 0, 20}, {10, 0, 0});
    system.draw(scene, none);
    check(scene.draws.size() == 1 && scene.draws[0].vertex_count == 20, "one draw of five billboards");
    if (scene.draws.size() != 1) return;
    check(scene.draws[0].blend == fl::Blend::Add && scene.draws[0].backdrop, "added, without depth");
    check(std::abs(scene.draws[0].vertices[0].position.x - 10) < 3, "born where the effect is attached");
    for (int i = 0; i < 40; ++i) system.update(0.1, at, 1);
    check(system.count() >= 9 && system.count() <= 11, "they die after a second: " + std::to_string(system.count()));
}

RE_TEST(effect_color_modulation_uses_the_framebuffer) {
    const fl::EffectFile file = fl::parse_effects(fl::Utf::parse(effect_utf(9, 3)));
    fl::ParticleSystem system(file, file.effects.at(0), 7);
    system.update(0.1, {}, 0);
    fl::SpriteBook sprites;
    fl::Scene scene = seen_from({0, 0, 4}, {});
    scene.background = 0xFF204080u;
    system.draw(scene, sprites);
    const fl::Image image = fl::render_software(scene, 160, 90);
    check(image.pixels[45 * 160 + 80] == 0xFF4080FFu, "white doubles the background and clamps at 255");
}

RE_TEST(effect_that_stops_emitting_dies_out) {
    const fl::EffectFile file = fl::parse_effects(fl::Utf::parse(effect_utf()));
    fl::ParticleSystem system(file, file.effects.at(0), 7);
    for (int i = 0; i < 5; ++i) system.update(0.1, fl::Mat4{}, 1);
    system.set_emitting(false);
    system.update(0.1, fl::Mat4{}, 1);
    check(system.count() == 5 && !system.finished(), "what flies goes on");
    for (int i = 0; i < 12; ++i) system.update(0.1, fl::Mat4{}, 1);
    check(system.count() == 0 && system.finished(), "then it is over");
}

RE_TEST(gun_range_counts_the_motor) {
    fl::GunArch gun;
    gun.muzzle_velocity = 100;
    gun.lifetime = 2;
    check(gun.range() == 200, "speed times lifetime");
    gun.motor_accel = 10;
    gun.motor_delay = 0.5;
    gun.motor_lifetime = 1;
    check(gun.range() == 210, "plus what the motor adds: " + std::to_string(gun.range()));
}

// Every effect file reads, and every effect in it plays without producing nonsense.
RE_TEST_DATA(data_effect_files_play) {
    long long files = 0, good = 0;
    Tally tally;
    for (const std::string& path : fl::list_files(game_dir)) {
        if (fl::extension(path) != ".ale") continue;
        ++files;
        try {
            good += play_file(path, tally);
        } catch (const std::exception& error) {
            if (files - good <= 5) check(false, path + ": " + error.what());
        }
    }
    check(files > 500 && good == files, std::to_string(good) + " of " + std::to_string(files) + " files");
    check(tally.known * 100 >= tally.parts * 99,
          "nodes found: " + std::to_string(tally.known) + " of " + std::to_string(tally.parts));
    check(tally.drawn * 10 >= tally.effects * 9,
          "effects drawing: " + std::to_string(tally.drawn) + " of " + std::to_string(tally.effects));
    re::test::progress("ale_files", good, files);
    re::test::progress("effect_nodes", tally.known, tally.parts);
    re::test::progress("effects_drawing_in_a_second", tally.drawn, tally.effects);
}

// The INI files lead to the effect inside each file and to the textures it names.
RE_TEST_DATA(data_effects_named_by_the_ini_files) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::EffectCatalogue catalogue = fl::load_effect_catalogue(install);
    long long visuals = 0, found = 0, textures = 0, pictured = 0;
    fl::SpriteBook shapes;
    for (const std::string& path : catalogue.shape_libraries) shapes.add(fl::Utf::parse(fl::read_file(path)));
    for (const auto& entry : catalogue.visuals) {
        const fl::VisEffect& visual = entry.second;
        if (visual.alchemy.empty()) continue;
        ++visuals;
        const fl::EffectFile file = fl::parse_effects(fl::Utf::parse(fl::read_file(visual.alchemy)));
        const fl::EffectDef* effect = file.effect(visual.crc);
        if (!effect) continue;
        ++found;
        fl::SpriteBook own;
        for (const std::string& path : visual.textures) own.add(fl::Utf::parse(fl::read_file(path)));
        for (const fl::EffectPart& part : effect->parts) {
            const fl::EffectNode* node = file.node(part.node);
            const std::string name = node ? node->text(fl::ale_id("BasicApp_TexName")) : std::string();
            if (name.empty()) continue;
            ++textures;
            pictured += own.cell(name, 0).image || shapes.cell(name, 0).image;
        }
    }
    check(catalogue.effects.size() > 500, std::to_string(catalogue.effects.size()) + " [Effect] sections");
    check(found * 100 >= visuals * 99, "found: " + std::to_string(found) + " of " + std::to_string(visuals));
    check(pictured * 100 >= textures * 95, "textures: " + std::to_string(pictured) + " of " + std::to_string(textures));
    re::test::progress("vis_effects", found, visuals);
    re::test::progress("effect_textures", pictured, textures);
}

RE_TEST_DATA(data_guns_have_speed_range_damage_and_effects) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::EffectCatalogue catalogue = fl::load_effect_catalogue(install);
    const auto guns = fl::load_guns(install);
    long long armed = 0, flashes = 0, shown = 0, beams = 0;
    for (const auto& entry : guns) {
        const fl::GunArch& gun = entry.second;
        armed += gun.range() > 0 && gun.hull_damage + gun.energy_damage > 0 && gun.refire_delay > 0;
        flashes += catalogue.visual(gun.flash_effect) != nullptr;
        // A projectile shows either particles or a beam.
        const auto effect = catalogue.effects.find(fl::lower(gun.projectile_effect));
        if (effect == catalogue.effects.end()) continue;
        shown += !effect->second.visual.empty() || !effect->second.beam.empty();
        beams += effect->second.visual.empty() && !effect->second.beam.empty();
    }
    const auto total = static_cast<long long>(guns.size());
    check(total > 400, std::to_string(total) + " guns");
    check(armed * 10 >= total * 9, "speed, rate and damage: " + std::to_string(armed));
    check(flashes * 10 >= total * 7, "muzzle flash: " + std::to_string(flashes));
    check(shown * 10 >= total * 7,
          "visible projectile: " + std::to_string(shown) + ", a beam and no particles: " + std::to_string(beams));
    const auto starter = guns.find("li_gun01_mark01");
    check(starter != guns.end() && starter->second.range() > 100 && !starter->second.hit_effect.empty(),
          "the first gun of Liberty");
    re::test::progress("guns_armed", armed, total);
    re::test::progress("gun_flashes", flashes, total);
    re::test::progress("gun_projectiles_shown", shown, total);
}

namespace {

// When to look, with what the game feeds in, and how fast the effect's place moves along -Z.
struct Moment {
    double seconds;
    float sparam;
    float speed;
};

// Plays the effect up to the moment, then looks from the side.
void picture_of(const fl::EffectCatalogue& catalogue, const std::string& name, const Moment& moment) {
    const std::unique_ptr<fl::EffectAsset> asset = fl::load_effect(catalogue, name);
    check(asset != nullptr, name + " does not load");
    if (!asset) return;
    fl::ParticleSystem system(asset->file, *asset->effect, 3);
    for (int step = 1; step <= std::lround(moment.seconds * 60); ++step)
        system.update(1.0 / 60, fl::translation({0, 0, -moment.speed * static_cast<float>(step) / 60}), moment.sparam);
    fl::Scene scene = seen_from({0, 0, 50}, {});
    system.draw(scene, asset->sprites);
    Bounds bounds;
    bounds.add(scene);
    check(!scene.draws.empty() && bounds.finite, name + " draws nothing");
    if (scene.draws.empty()) return;
    for (const fl::Draw& draw : scene.draws) check(draw.texture != nullptr, name + " lacks a texture");
    const fl::Vec3 middle = (bounds.low + bounds.high) * 0.5f;
    const float size = std::max(1.0f, fl::length(bounds.high - bounds.low));
    scene = seen_from(middle + fl::normalize({1, 0.35f, 0.25f}) * (size * 0.9f), middle);
    system.draw(scene, asset->sprites);
    const fl::Image picture = fl::render_software(scene, 960, 540);
    const auto lit = std::count_if(picture.pixels.begin(), picture.pixels.end(),
                                   [](std::uint32_t p) { return (p & 0xE0E0E0u) != 0; });
    check(lit > 200, name + " lit pixels: " + std::to_string(lit));
    if (const char* folder = std::getenv("FREELANCER_PICTURES"))
        fl::write_bmp(std::string(folder) + "/effect-" + name + ".bmp", picture);
}

}  // namespace

// An engine flame, its trail and a muzzle flash, to look at.
RE_TEST_DATA(data_picture_of_engine_and_gun_effects) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::EffectCatalogue catalogue = fl::load_effect_catalogue(install);
    // What the game feeds in: up to 0.9 the thrust, 1 under cruise (read off the curves of these effects).
    picture_of(catalogue, "gf_li_smallengine01_fire", {1, 0.9f, 0});
    picture_of(catalogue, "gf_li_smallengine01_playtrail", {1, 1, 0});
    picture_of(catalogue, "li_laser_01_flash", {0.1, 1, 0});
    picture_of(catalogue, "li_laser_01_impact", {0.15, 1, 0});
}

// The frames of an explosion lie in four rows: it flares up in the first and is smoke in the last.
RE_TEST_DATA(data_frames_of_an_explosion_run_from_flash_to_smoke) {
    const fl::Install install = fl::open_install(game_dir);
    for (const std::string& path : fl::list_files(fl::resolve(install.data_dir, "fx"))) {
        if (fl::extension(path) != ".txm") continue;
        const fl::Bytes file = fl::read_file(path);
        const fl::Utf utf = fl::Utf::parse(file);
        const auto animations = fl::parse_frame_animations(utf);
        const auto found = animations.find("xp_herm");
        if (found == animations.end()) continue;
        const fl::UtfNode* data = utf.root().find("texture library/xp_herm_0/MIP0");
        check(data != nullptr && found->second.frames.size() == 16, "sixteen frames of one picture");
        if (!data) return;
        const fl::Image picture = fl::decode_texture(data->data, fl::TgaRows::AsStored);
        const auto glow = [&](const fl::FrameRect& rect) {
            const auto x0 = static_cast<int>(rect.left * static_cast<float>(picture.width));
            const auto x1 = static_cast<int>(rect.right * static_cast<float>(picture.width));
            const auto y0 = static_cast<int>(rect.top * static_cast<float>(picture.height));
            const auto y1 = static_cast<int>(rect.bottom * static_cast<float>(picture.height));
            double sum = 0;
            for (int y = y0; y < y1; ++y)
                for (int x = x0; x < x1; ++x)
                    sum += picture.pixels[static_cast<size_t>(y) * static_cast<size_t>(picture.width) +
                                          static_cast<size_t>(x)] >>
                               8 &
                           255u;
            return sum;
        };
        const double flare = glow(found->second.frames[2]), smoke = glow(found->second.frames[15]);
        check(flare > 2 * smoke, std::to_string(flare) + " at first, " + std::to_string(smoke) + " at last");
        return;
    }
    check(false, "no xp_herm");
}
