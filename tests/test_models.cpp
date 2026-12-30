// Models, materials and the first picture, checked against the real game. Skipped without game data.
#include <algorithm>
#include <cmath>
#include <exception>
#include <string>

#include "assets/ini.h"
#include "assets/material.h"
#include "assets/model.h"
#include "core/bmp.h"
#include "core/files.h"
#include "data/install.h"
#include "data/scenery.h"
#include "data/ships.h"
#include "re/test.h"
#include "render/model_scene.h"
#include "render/soft_renderer.h"
#include "render/system_scene.h"

namespace {

using re::test::check;

struct Ship {
    fl::Model model;
    fl::MaterialLibrary materials;
};

Ship load_ship(const std::string& game, const std::string& nickname) {
    const fl::ShipArch arch = fl::find_ship(fl::open_install(game), nickname);
    const fl::Utf model = fl::Utf::parse(fl::read_file(arch.model));
    Ship ship{fl::load_model(model), {}};
    ship.materials.add(model);
    for (const std::string& path : arch.materials) ship.materials.add(fl::Utf::parse(fl::read_file(path)));
    return ship;
}

// Share of the triangles whose winding agrees with the normals of their corners.
double front_facing_share(const fl::Scene& scene) {
    long long agree = 0, total = 0;
    for (const fl::Draw& draw : scene.draws) {
        for (size_t i = 0; i + 2 < draw.index_count; i += 3) {
            const fl::Vertex& a = draw.vertices[draw.indices[i]];
            const fl::Vertex& b = draw.vertices[draw.indices[i + 1]];
            const fl::Vertex& c = draw.vertices[draw.indices[i + 2]];
            const fl::Vec3 face = fl::cross(b.position - a.position, c.position - a.position);
            agree += fl::dot(face, a.normal + b.normal + c.normal) > 0 ? 1 : 0;
            ++total;
        }
    }
    return total ? static_cast<double>(agree) / static_cast<double>(total) : 0;
}

size_t covered(const fl::Image& image, std::uint32_t background) {
    return static_cast<size_t>(std::count_if(image.pixels.begin(), image.pixels.end(),
                                             [&](std::uint32_t pixel) { return pixel != background; }));
}

}  // namespace

// Every part, mesh and material of the player's ship resolves.
RE_TEST_DATA(data_ship_loads) {
    const Ship ship = load_ship(game_dir, "li_fighter");
    check(ship.model.parts.size() == 7, "seven parts: " + std::to_string(ship.model.parts.size()));
    for (const fl::ModelPart& part : ship.model.parts) {
        check(!part.levels.empty() && ship.model.meshes.count(part.levels[0].mesh), "mesh of " + part.name);
        if (part.levels.empty() || !ship.model.meshes.count(part.levels[0].mesh)) continue;
        const fl::MeshRef& ref = part.levels[0];
        for (size_t g = 0; g < ref.group_count; ++g) {
            const fl::MeshGroup& group = ship.model.meshes.at(ref.mesh).groups.at(ref.first_group + g);
            const fl::Material* material = ship.materials.material(group.material);
            check(material != nullptr, "material of " + part.name);
            if (material && !material->texture.empty())
                check(ship.materials.texture(material->texture) != nullptr, "texture " + material->texture);
        }
    }
    const fl::Scene scene = fl::show_model(ship.model, ship.materials, 0, 16.0f / 9.0f);
    check(front_facing_share(scene) > 0.99, "triangles are counter-clockwise seen from their front");
}

// The first picture: the ship in 1920x1080, lit from one side, turning.
RE_TEST_DATA(data_ship_picture) {
    const Ship ship = load_ship(game_dir, "li_fighter");
    fl::Scene scene = fl::show_model(ship.model, ship.materials, 0.6f, 16.0f / 9.0f);
    const fl::Image image = fl::render_software(scene, 1920, 1080);
    const size_t ship_pixels = covered(image, scene.background);
    check(ship_pixels > 150000 && ship_pixels < 1500000, "ship pixels: " + std::to_string(ship_pixels));

    std::vector<std::uint32_t> colors(image.pixels);
    std::sort(colors.begin(), colors.end());
    const auto distinct = std::unique(colors.begin(), colors.end()) - colors.begin();
    check(distinct > 2000, "textured surface, colours: " + std::to_string(distinct));

    const fl::Scene turned = fl::show_model(ship.model, ship.materials, 1.8f, 16.0f / 9.0f);
    check(fl::render_software(turned, 1920, 1080).pixels != image.pixels, "turning changes the picture");

    fl::Vec3& to_light = scene.lightings[0].lights[0].at;
    to_light = to_light * -1.0f;
    check(fl::render_software(scene, 1920, 1080).pixels != image.pixels, "the light direction changes the picture");

    fl::write_bmp(game_dir + "/../ship.bmp", image);  // .local/ship.bmp, to look at
}

// Every model file of the game loads: parts, joints, meshes, and no triangle outside its mesh.
RE_TEST_DATA(data_all_models_load) {
    long long total = 0, good = 0;
    for (const std::string& path : fl::list_files(game_dir)) {
        if (fl::extension(path) != ".cmp" && fl::extension(path) != ".3db") continue;
        ++total;
        try {
            fl::load_model(fl::Utf::parse(fl::read_file(path)));
            ++good;
        } catch (const std::exception& error) {
            if (total - good <= 5) check(false, path + ": " + error.what());
        }
    }
    check(total > 0 && good == total, "models: " + std::to_string(good) + " of " + std::to_string(total));
    re::test::progress("models", good, total);
}

namespace {

std::string raw_nickname_of(const fl::IniSection& section) {
    for (const fl::IniEntry& entry : section.entries)
        if (entry.name == "nickname" && !entry.values.empty()) return entry.values[0].text;
    return "";
}

std::vector<std::string> ship_nicknames(const std::string& game) {
    std::vector<std::string> names;
    for (const fl::DataFile& file : fl::open_install(game).data_files) {
        if (file.key != "ships" || file.path.empty()) continue;
        for (const fl::IniSection& section : fl::parse_ini(fl::read_file(file.path)))
            if (section.name == "Ship") names.push_back(raw_nickname_of(section));
    }
    return names;
}

}  // namespace

// Every ship of the game finds its model and its material libraries, and they load.
RE_TEST_DATA(data_all_ships_load) {
    long long total = 0, good = 0;
    for (const std::string& nickname : ship_nicknames(game_dir)) {
        ++total;
        try {
            load_ship(game_dir, nickname);
            ++good;
        } catch (const std::exception& error) {
            if (total - good <= 5) check(false, nickname + ": " + error.what());
        }
    }
    check(total > 0 && good == total, "ships: " + std::to_string(good) + " of " + std::to_string(total));
    re::test::progress("ships", good, total);
}

// Guns, engines and docking points of the ships: every one has a place and a proper rotation.
RE_TEST_DATA(data_hardpoints_of_all_ships) {
    const fl::Install install = fl::open_install(game_dir);
    size_t hardpoints = 0, models = 0, broken = 0;
    for (const std::string& path : fl::list_files(fl::resolve(install.data_dir, "ships"))) {
        if (fl::extension(path) != ".cmp") continue;
        const fl::Utf utf = fl::Utf::parse(fl::read_file(path));
        const fl::Model model = fl::load_model(utf);
        models += model.hardpoints.empty() ? 0 : 1;
        for (const fl::Hardpoint& point : model.hardpoints) {
            const fl::Vec3 axis = fl::transform_direction(point.transform, {1, 0, 0});
            broken += std::abs(fl::length(axis) - 1.0f) > 0.01f ? 1 : 0;
            ++hardpoints;
        }
    }
    check(models > 40 && hardpoints > 1000 && broken == 0, std::to_string(hardpoints) + " hardpoints on " +
                                                               std::to_string(models) + " ship models, " +
                                                               std::to_string(broken) + " broken");
    const Ship ship = load_ship(game_dir, "li_fighter");
    check(std::any_of(ship.model.hardpoints.begin(), ship.model.hardpoints.end(),
                      [](const fl::Hardpoint& p) { return p.name.find("HpWeapon") == 0; }),
          "the player's ship has gun mounts");
}

RE_TEST(lod_ranges_replace_the_switch_distances_of_the_model) {
    fl::Model model;
    fl::ModelPart part;
    part.name = "Hull";
    part.levels.resize(3);
    part.reach = {100, 1000, 1000000};
    model.parts.push_back(part);
    check(fl::level_at(model.parts[0], 100) == 0 && fl::level_at(model.parts[0], 101) == 1, "the model's own");
    fl::set_lod_ranges(model, {{"", {0, 2000, 15000}}});
    check(fl::level_at(model.parts[0], 1999) == 0 && fl::level_at(model.parts[0], 14999) == 1, "the archetype's");
    check(fl::level_at(model.parts[0], 20000) == 2, "a level the data does not name keeps the model's distance");
    fl::set_lod_ranges(model, {{"", {0, 10, 20, 30}}, {"hull", {0, 50, 60, 70}}});
    check(fl::level_at(model.parts[0], 40) == 0 && fl::level_at(model.parts[0], 71) == -1, "one part by name, gone");
    check(fl::level_at(fl::ModelPart{}, 1e9f) == 0, "a model without distances stays");
}

// A station as the flight sees it, from nearer and farther, through a camera with the game's field of view.
RE_TEST_DATA(data_far_station_draws_a_lower_level) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Archetype arch = fl::load_archetypes(install).at("largestation1");
    const std::unique_ptr<fl::Asset> station = fl::load_asset(install, arch);
    const auto triangles = [&](float distance, float fov) {
        fl::Scene scene;
        scene.view = fl::look_at({0, 0, -distance}, {0, 0, 0}, {0, 1, 0});
        scene.projection = fl::perspective(fov, 16.0f / 9, 1, 100000);
        fl::add_model(scene, station->model, station->materials, fl::Mat4{});
        size_t count = 0;
        for (const fl::Draw& draw : scene.draws) count += draw.index_count / 3;
        return count;
    };
    const float fov = 0.966f;
    const size_t nearby = triangles(1000, fov), middle = triangles(5500, fov), distant = triangles(20000, fov);
    std::printf("largestation1: %zu triangles at 1 km, %zu at 5.5 km, %zu at 20 km\n", nearby, middle, distant);
    check(nearby > middle && middle > distant && distant > 0, "a lower level the farther it is");
    check(triangles(60000, fov) == 0, "not drawn beyond its last range");
    check(triangles(20000, fov / 10) == nearby, "a zoom shows the fine level again");
}

// A type with "Et" adds its texture and leaves "Ec" out, all others the other way round.
RE_TEST_DATA(data_windows_of_stations_glow) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Scenery scenery = fl::load_scenery(install, fl::load_system(install, "Li01"));
    const fl::Body& missouri = scenery.bodies.at(fl::focus_body(scenery, "Li01_03"));
    fl::Scene scene;
    fl::add_model(scene, missouri.asset->model, missouri.asset->materials, missouri.world);
    size_t windows = 0;
    for (const fl::Draw& draw : scene.draws) windows += draw.glow_texture ? 1 : 0;
    check(windows > 0, "the battleship Missouri has lit windows: " + std::to_string(windows));
    size_t glowing = 0;
    for (const fl::Body& body : scenery.bodies)
        for (const auto& entry : body.asset->materials.materials) {
            const fl::Material& material = entry.second;
            glowing += material.glow != 0 ? 1 : 0;
            if (material.glow_texture.empty()) continue;
            check(material.glow == 0 && body.asset->materials.texture(material.glow_texture) != nullptr,
                  material.name + " glows by " + material.glow_texture);
        }
    check(glowing > 0, "and other materials by their colour");
}
